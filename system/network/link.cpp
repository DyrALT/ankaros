#include "link.h"

#include "config.h"

#include <arpa/inet.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ankaros {

namespace {

constexpr const char *resolvPath = "/etc/resolv.conf";

void writeResolvConf(const std::string &interface, const std::vector<std::string> &dns,
                     bool first = false)
{
    std::string old;
    readFile(resolvPath, old);
    const std::string text = updateResolvConf(old, interface, dns, first);
    if (text == old)
        return;
    // /run'daki dosyaya bağlantıdır, yerine yenisi konmaz, içeriği yazılır
    if (FILE *file = fopen(resolvPath, "we")) {
        fputs(text.c_str(), file);
        fclose(file);
    }
}

} // namespace

double now()
{
    timespec time{};
    clock_gettime(CLOCK_MONOTONIC, &time);
    return static_cast<double>(time.tv_sec) + static_cast<double>(time.tv_nsec) / 1e9;
}

void say(const std::string &message)
{
    printf("%s\n", message.c_str());
    fflush(stdout);
}

pid_t spawn(const std::vector<std::string> &arguments)
{
    std::vector<char *> argv;
    for (const std::string &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);
    const pid_t pid = fork();
    if (pid == 0) {
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    return pid;
}

bool run(const std::vector<std::string> &arguments)
{
    const pid_t pid = spawn(arguments);
    int status = 0;
    if (pid < 0 || waitpid(pid, &status, 0) != pid)
        return false;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

std::string readTrimmed(const std::string &path)
{
    std::string text;
    readFile(path, text);
    return std::string(trim(text));
}

bool replaceFile(const std::string &path, const std::string &text, mode_t mode)
{
    const std::string temporary = path + ".yeni";
    unlink(temporary.c_str());
    const int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, mode);
    if (fd < 0)
        return false;
    bool ok = write(fd, text.data(), text.size()) == static_cast<ssize_t>(text.size());
    ok = fsync(fd) == 0 && ok;
    ok = close(fd) == 0 && ok;
    if (ok && rename(temporary.c_str(), path.c_str()) == 0)
        return true;
    unlink(temporary.c_str());
    return false;
}

void Link::setInterface(const std::string &name)
{
    if (name == m_interface)
        return;
    if (!m_interface.empty())
        down();
    m_interface = name;
    if (!name.empty())
        run({"ip", "link", "set", name, "up"});
}

std::string Link::up(const NetworkConfig &config)
{
    const std::string error = validateNetworkConfig(config);
    if (!error.empty())
        return error;
    clear();
    m_config = config;
    m_active = true;
    if (config.mode == "dhcp") {
        startDhcp();
        return {};
    }
    if (!run({"ip", "addr", "add", config.address, "dev", m_interface}))
        return "Adres ayarlanamadı";
    if (!config.gateway.empty()) {
        std::vector<std::string> route = {"ip",  "route",        "replace", "default",
                                          "via", config.gateway, "dev",     m_interface};
        if (m_metric > 0) {
            route.push_back("metric");
            route.push_back(std::to_string(m_metric));
        }
        if (!run(route))
            return "Ağ geçidi ayarlanamadı";
    }
    writeResolvConf(m_interface, config.dns, m_metric == 0);
    say(m_interface + ": statik adres " + config.address);
    return {};
}

void Link::down()
{
    if (!m_active)
        return;
    m_active = false;
    clear();
    say(m_interface + ": bağlantı kesildi");
}

std::string Link::configure(const NetworkConfig &config)
{
    if (m_active)
        return up(config);
    const std::string error = validateNetworkConfig(config);
    if (error.empty())
        m_config = config;
    return error;
}

void Link::clear()
{
    stopDhcp();
    run({"ip", "addr", "flush", "dev", m_interface});
    writeResolvConf(m_interface, {});
}

void Link::startDhcp()
{
    // -f: ön planda kal, -S: günlüğü syslog'a yaz. Adresi, rotayı ve resolv.conf'u BusyBox'ın
    // varsayılan betiği ayarlar (/usr/share/udhcpc/default.script). Wi-Fi'nin rota önceliğini
    // default.script.d/ag-onceligi düzeltir.
    m_dhcp = spawn({"udhcpc", "-f", "-S", "-i", m_interface});
    m_dhcpRestartAt = -1;
    say(m_interface + ": DHCP başladı (pid " + std::to_string(m_dhcp) + ")");
}

void Link::stopDhcp()
{
    m_dhcpRestartAt = -1;
    if (m_dhcp <= 0)
        return;
    // SIGTERM alan udhcpc adresi bırakmaz, clear() temizler
    kill(m_dhcp, SIGTERM);
    int status = 0;
    waitpid(m_dhcp, &status, 0);
    m_dhcp = 0;
}

void Link::childExited(pid_t pid)
{
    if (pid != m_dhcp)
        return;
    m_dhcp = 0;
    say(m_interface + ": udhcpc bitti, 2 sn sonra yeniden başlatılacak");
    m_dhcpRestartAt = now() + 2.0;
}

void Link::update()
{
    if (m_dhcpRestartAt >= 0 && now() >= m_dhcpRestartAt)
        startDhcp();
}

std::string Link::address() const
{
    std::string address;
    ifaddrs *list = nullptr;
    if (m_interface.empty() || getifaddrs(&list) != 0)
        return address;
    for (ifaddrs *entry = list; entry; entry = entry->ifa_next) {
        if (!entry->ifa_addr || entry->ifa_addr->sa_family != AF_INET ||
            m_interface != entry->ifa_name)
            continue;
        char text[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in *>(entry->ifa_addr)->sin_addr, text,
                  sizeof text);
        const uint32_t mask =
            ntohl(reinterpret_cast<sockaddr_in *>(entry->ifa_netmask)->sin_addr.s_addr);
        address = std::string(text) + "/" + std::to_string(__builtin_popcount(mask));
        break;
    }
    freeifaddrs(list);
    return address;
}

std::string Link::gateway() const
{
    std::string route;
    readFile("/proc/net/route", route);
    return defaultGateway(route, m_interface);
}

std::string Link::dns() const
{
    std::string resolv;
    readFile(resolvPath, resolv);
    return joinWords(nameservers(resolv, m_interface));
}

std::string Link::mac() const
{
    return m_interface.empty() ? "" : readTrimmed("/sys/class/net/" + m_interface + "/address");
}

} // namespace ankaros
