// ankaros-network: ağ servisi. Ayrıntılar: docs/ag.md, kararlar 0011 ve 0024.
//
// Kablolu ağı /etc/ankaros/network.conf'a, Wi-Fi'yi /etc/ankaros/wifi.conf'a göre açar. Durumu
// çekirdekten ve wpa_supplicant'tan okur, değişiklikleri /run/ankaros/network.sock'a abone olan
// istemcilere (alt çubuk, Ayarlar › Ağ) gönderir.
#include "config.h"
#include "control.h"
#include "link.h"
#include "netconfig.h"
#include "protocol.h"
#include "wifi.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <grp.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <pwd.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace ankaros;

namespace {

constexpr const char *configPath = "/etc/ankaros/network.conf";
constexpr double refreshDelay = 0.3; // ardışık netlink olaylarını tek güncellemede topla
constexpr double periodicRefresh =
    5.0; // resolv.conf gibi netlink'in bildirmediği değişiklikler için

// Kullanıcı netdev grubunda mı (ağ ayarını değiştirme yetkisi)
bool inNetdevGroup(uid_t uid)
{
    if (uid == 0)
        return true;
    const passwd *user = getpwuid(uid);
    const group *netdev = getgrnam("netdev");
    if (!user || !netdev)
        return false;
    gid_t groups[64];
    int count = 64;
    if (getgrouplist(user->pw_name, user->pw_gid, groups, &count) < 0)
        return false;
    for (int i = 0; i < count; ++i) {
        if (groups[i] == netdev->gr_gid)
            return true;
    }
    return false;
}

// Bilgisayardaki ağ kartları. Kablolu kartın adı bilgisayara göre değişir (eth0, enp3s0).
struct Cards
{
    std::string wired;
    std::string wifi;
};

Cards findCards()
{
    const std::string root = "/sys/class/net/";
    std::vector<std::string> names;
    if (DIR *directory = opendir(root.c_str())) {
        while (const dirent *entry = readdir(directory))
            names.push_back(entry->d_name);
        closedir(directory);
    }
    std::sort(names.begin(), names.end());
    Cards cards;
    for (const std::string &name : names) {
        // Gerçek kartların device bağlantısı vardır (lo, köprü gibi sanal arayüzlerin yoktur)
        if (access((root + name + "/device").c_str(), F_OK) != 0 ||
            readTrimmed(root + name + "/type") != "1")
            continue;
        std::string &slot =
            access((root + name + "/phy80211").c_str(), F_OK) == 0 ? cards.wifi : cards.wired;
        if (slot.empty())
            slot = name;
    }
    return cards;
}

class NetworkService
{
public:
    NetworkService(int epollFd, Wifi::Finished finished)
        : m_wifi(epollFd, std::move(finished))
    {}

    void start();
    std::vector<std::string> status() const;
    std::string apply(const NetworkConfig &config) { return m_wired.configure(config); }
    Wifi &wifi() { return m_wifi; }
    void childExited(pid_t pid);
    void update(ControlServer &control);
    double timeout() const;
    void requestRefresh() { m_refreshAt = std::min(m_refreshAt, now() + refreshDelay); }
    void refreshNow() { m_refreshAt = 0; }
    void shutdown();

private:
    void syncCards();

    Link m_wired{0};
    Wifi m_wifi;
    double m_refreshAt = 0;
    std::vector<std::string> m_lastStatus;
};

void NetworkService::start()
{
    std::string text;
    readFile(configPath, text);
    NetworkConfig config = parseNetworkConfig(text);
    const std::string error = validateNetworkConfig(config);
    if (!error.empty()) {
        say("network.conf geçersiz (" + error + "), DHCP kullanılıyor");
        config = {};
    }
    m_wired.configure(config);
    run({"ip", "link", "set", "lo", "up"});
    syncCards();
}

// Takılan ya da çıkarılan kartlar ve kablo
void NetworkService::syncCards()
{
    const Cards cards = findCards();
    m_wired.setInterface(cards.wired);
    m_wifi.setInterface(cards.wifi);
    const bool carrier =
        !cards.wired.empty() && readTrimmed("/sys/class/net/" + cards.wired + "/carrier") == "1";
    if (carrier && !m_wired.active()) {
        const std::string error = m_wired.up(m_wired.config());
        if (!error.empty())
            say(cards.wired + ": " + error);
    } else if (!carrier) {
        m_wired.down();
    }
}

void NetworkService::childExited(pid_t pid)
{
    m_wired.childExited(pid);
    m_wifi.childExited(pid);
}

std::vector<std::string> NetworkService::status() const
{
    const NetworkConfig &config = m_wired.config();
    std::vector<std::string> lines = {
        "interface\t" + m_wired.interface(),
        std::string("carrier\t") + (m_wired.active() ? "1" : "0"),
        "mac\t" + m_wired.mac(),
        "mode\t" + config.mode,
        "address\t" + m_wired.address(),
        "gateway\t" + m_wired.gateway(),
        "dns\t" + m_wired.dns(),
        "config.address\t" + config.address,
        "config.gateway\t" + config.gateway,
        "config.dns\t" + joinWords(config.dns),
    };
    m_wifi.appendStatus(lines);
    return lines;
}

void NetworkService::update(ControlServer &control)
{
    m_wired.update();
    m_wifi.update();
    const double t = now();
    if (t >= m_refreshAt) {
        m_refreshAt = t + periodicRefresh;
        syncCards();
        m_wifi.refresh();
        std::vector<std::string> current = status();
        if (current != m_lastStatus) {
            m_lastStatus = std::move(current);
            control.broadcast(m_lastStatus);
        }
    }
}

double NetworkService::timeout() const
{
    double earliest = m_refreshAt;
    for (double time : {m_wired.deadline(), m_wifi.deadline()}) {
        if (time >= 0)
            earliest = std::min(earliest, time);
    }
    return std::max(0.0, earliest - now());
}

void NetworkService::shutdown()
{
    m_wifi.shutdown();
    m_wired.down();
}

// Protokolde boş alan "-" ile yazılır (ardışık sekmeler tek sayılır)
std::string field(const std::vector<std::string> &command, size_t index)
{
    return index < command.size() && command[index] != "-" ? command[index] : "";
}

// "dhcp" ya da "static ADRES GEÇİT DNS"
NetworkConfig configFrom(const std::vector<std::string> &command, size_t index)
{
    NetworkConfig config;
    config.mode = field(command, index);
    if (config.mode == "static") {
        config.address = field(command, index + 1);
        config.gateway = field(command, index + 2);
        config.dns = splitWords(field(command, index + 3));
    }
    return config;
}

// "wifi ..." komutları. Ağ adı onaltılıktır.
ControlServer::Reply wifiCommand(Wifi &wifi, const std::vector<std::string> &command)
{
    ControlServer::Reply reply;
    const std::string name = field(command, 1);
    if (name == "on" || name == "off") {
        reply.error = wifi.setEnabled(name == "on");
        return reply;
    }
    if (name == "scan") {
        reply.error = wifi.scan();
        return reply;
    }
    std::string ssid;
    if (!fromHex(field(command, 2), ssid) || ssid.empty()) {
        reply.error = "Ağ adı geçersiz";
    } else if (name == "connect") {
        // Şifre "-" olabilir, field() kullanılmaz
        reply.error = wifi.connect(ssid, command.size() > 3 ? command[3] : "");
        reply.deferred = reply.error.empty();
    } else if (name == "forget") {
        reply.error = wifi.forget(ssid);
    } else if (name == "autoconnect") {
        reply.error = wifi.setAutoconnect(ssid, field(command, 3) == "yes");
    } else if (name == "set") {
        reply.error = wifi.configure(ssid, configFrom(command, 3));
    } else {
        reply.error = "bilinmeyen komut: wifi " + name;
    }
    return reply;
}

int openNetlink()
{
    const int fd = socket(AF_NETLINK, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, NETLINK_ROUTE);
    sockaddr_nl address{};
    address.nl_family = AF_NETLINK;
    address.nl_groups = RTMGRP_LINK | RTMGRP_IPV4_IFADDR | RTMGRP_IPV4_ROUTE;
    if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0) {
        say(std::string("netlink açılamadı: ") + strerror(errno));
        return -1;
    }
    return fd;
}

} // namespace

int main()
{
    if (getuid() != 0) {
        fprintf(stderr, "ankaros-network root olarak çalışmalıdır\n");
        return 1;
    }
    sigset_t signals;
    sigemptyset(&signals);
    for (int signal : {SIGCHLD, SIGTERM, SIGINT, SIGHUP, SIGPIPE})
        sigaddset(&signals, signal);
    sigprocmask(SIG_BLOCK, &signals, nullptr);
    const int signalFd = signalfd(-1, &signals, SFD_NONBLOCK | SFD_CLOEXEC);
    const int netlinkFd = openNetlink();
    const int epollFd = epoll_create1(EPOLL_CLOEXEC);
    for (int fd : {signalFd, netlinkFd}) {
        if (fd < 0)
            continue;
        epoll_event event{};
        event.events = EPOLLIN;
        event.data.fd = fd;
        epoll_ctl(epollFd, EPOLL_CTL_ADD, fd, &event);
    }

    ControlServer control;
    NetworkService service(epollFd, [&control](const std::string &error) {
        ControlServer::Reply reply;
        reply.error = error;
        control.complete(reply);
    });
    mkdir("/run/ankaros", 0755);
    const bool listening = control.listen(
        networkSocketPath, epollFd, [&service](const std::vector<std::string> &command, uid_t uid) {
            ControlServer::Reply reply;
            const std::string &name = command[0];
            if (name == "status" || name == "watch") {
                reply.lines = service.status();
                reply.subscribe = name == "watch";
                return reply;
            }
            if (name != "set" && name != "wifi") {
                reply.error = "bilinmeyen komut: " + name;
                return reply;
            }
            if (!inNetdevGroup(uid)) {
                reply.error = "Ağ ayarını değiştirme yetkiniz yok";
                return reply;
            }
            if (name == "wifi") {
                reply = wifiCommand(service.wifi(), command);
            } else {
                const NetworkConfig config = configFrom(command, 1);
                reply.error = service.apply(config);
                if (reply.error.empty() &&
                    !replaceFile(configPath, formatNetworkConfig(config), 0644))
                    reply.error = "Ayar kaydedilemedi";
            }
            service.refreshNow();
            return reply;
        });
    if (!listening) {
        fprintf(stderr, "soket açılamadı: %s: %s\n", networkSocketPath, strerror(errno));
        return 1;
    }
    service.start();

    for (;;) {
        const double timeout = service.timeout();
        epoll_event events[16];
        const int count = epoll_wait(epollFd, events, 16, static_cast<int>(timeout * 1000) + 1);
        for (int i = 0; i < count; ++i) {
            const int fd = events[i].data.fd;
            if (fd == netlinkFd) {
                char buffer[8192];
                while (recv(netlinkFd, buffer, sizeof buffer, 0) > 0) {
                }
                service.requestRefresh();
            } else if (fd == signalFd) {
                signalfd_siginfo info{};
                while (read(signalFd, &info, sizeof info) == sizeof info) {
                    if (info.ssi_signo == SIGCHLD) {
                        int status = 0;
                        pid_t pid;
                        while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
                            service.childExited(pid);
                    } else if (info.ssi_signo == SIGTERM || info.ssi_signo == SIGINT) {
                        service.shutdown();
                        return 0;
                    }
                }
            } else if (service.wifi().handle(fd)) {
                service.refreshNow();
            } else {
                control.handle(fd);
            }
        }
        service.update(control);
    }
}
