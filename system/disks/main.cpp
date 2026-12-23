// ankaros-disks: çıkarılabilir diskler (USB bellek, SD kart). Ayrıntılar: docs/dosyalar.md, karar
// 0027.
//
// Takılan diskleri udev'den öğrenir, /run/ankaros/disks.sock'a abone olan istemcilere (masaüstü,
// Dosyalar) listeler. Bağlamayı kendisi başlatmaz: oturumu açık kullanıcının masaüstü ister,
// böylece giriş ekranında ve ekran kilitliyken takılan bellek açılmaz.
#include "command.h"
#include "config.h"
#include "control.h"
#include "protocol.h"
#include "volume.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <linux/netlink.h>
#include <map>
#include <pwd.h>
#include <set>
#include <sys/epoll.h>
#include <sys/mount.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace ankaros;

namespace {

// Bir disk takılınca udev ardı ardına olay gönderir, tek güncellemede toplanır
constexpr int refreshDelay = 300; // ms

void say(const std::string &message)
{
    std::printf("ankaros-disks: %s\n", stripControlCharacters(message).c_str());
    std::fflush(stdout);
}

std::string readTrimmed(const std::string &path)
{
    std::string text;
    readFile(path, text);
    return std::string(trim(text));
}

std::vector<std::string> listDirectory(const std::string &path)
{
    std::vector<std::string> names;
    if (DIR *directory = opendir(path.c_str())) {
        while (const dirent *entry = readdir(directory)) {
            if (entry->d_name[0] != '.')
                names.push_back(entry->d_name);
        }
        closedir(directory);
    }
    std::sort(names.begin(), names.end());
    return names;
}

struct Volume
{
    std::string id;     // sdb1
    std::string disk;   // sdb
    std::string device; // 8:17
    std::string type;
    std::string name;
    std::string target; // bağlıysa klasörü
};

bool insideMedia(const std::string &target)
{
    return target.starts_with(std::string(mediaDirectory) + "/");
}

std::vector<MountEntry> mounts()
{
    std::string text;
    readFile("/proc/self/mountinfo", text);
    return parseMountInfo(text);
}

// Sökülüp takılabilen disk mi: USB'ye bağlı diskler ve SD kartlar
bool isExternal(const std::string &disk)
{
    char path[4096];
    const std::string link = "/sys/block/" + disk;
    if (!realpath(link.c_str(), path))
        return false;
    return std::strstr(path, "/usb") || readTrimmed(link + "/device/type") == "SD";
}

std::vector<Volume> findVolumes()
{
    std::vector<Volume> volumes;
    const std::vector<MountEntry> mounted = mounts();
    for (const std::string &disk : listDirectory("/sys/block")) {
        if (!isExternal(disk))
            continue;
        const std::string root = "/sys/block/" + disk;
        std::vector<std::pair<std::string, std::string>> parts; // ad, klasör
        for (const std::string &entry : listDirectory(root)) {
            if (access((root + "/" + entry + "/partition").c_str(), F_OK) == 0)
                parts.emplace_back(entry, root + "/" + entry);
        }
        if (parts.empty())
            parts.emplace_back(disk, root);
        std::vector<Volume> found;
        // ankaros bu diskten çalışıyorsa (kurulum diski, veri diski) disk hiç gösterilmez
        bool system = false;
        for (const auto &[id, path] : parts) {
            Volume volume = {id, disk, readTrimmed(path + "/dev"), "", "", ""};
            for (const MountEntry &entry : mounted) {
                if (entry.device != volume.device)
                    continue;
                if (insideMedia(entry.target))
                    volume.target = entry.target;
                else
                    system = true;
            }
            std::string data;
            readFile("/run/udev/data/b" + volume.device, data);
            const FilesystemInfo info = parseUdevData(data);
            if (info.efi || mountSettings(info.type, 0, 0).driver.empty())
                continue;
            volume.type = info.type;
            volume.name = volume.target.empty()
                              ? folderName(info.label)
                              : volume.target.substr(std::strlen(mediaDirectory) + 1);
            found.push_back(volume);
        }
        if (!system)
            volumes.insert(volumes.end(), found.begin(), found.end());
    }
    return volumes;
}

std::string mountError(int code)
{
    switch (code) {
    case EINVAL:
    case EUCLEAN:
    case EIO:
        return "Bellek okunamadı, dosya sistemi bozuk olabilir.";
    case ENODEV:
        return "Bu biçim desteklenmiyor.";
    default:
        return std::string("Bellek açılamadı: ") + std::strerror(code);
    }
}

class DiskService
{
public:
    explicit DiskService(ControlServer &control)
        : m_control(control)
    {}

    std::vector<std::string> status() const;
    void refresh();
    std::string mountVolume(const std::string &id, uid_t uid);
    std::string eject(const std::string &id);
    void childExited(pid_t pid, int status);
    void unmountAll();

private:
    void cleanUp();
    void publish();

    ControlServer &m_control;
    std::vector<Volume> m_volumes;
    std::vector<std::string> m_lastStatus;
    std::map<std::string, uid_t> m_owners; // bölüm -> bağlatan kullanıcı
    std::set<std::string> m_ejected;       // çıkarıldı ama henüz çekilmedi
    pid_t m_child = -1;
    std::string m_ejecting; // çıkarılan disk
};

std::vector<std::string> DiskService::status() const
{
    std::vector<std::string> lines;
    for (const Volume &volume : m_volumes) {
        const char *state = m_ejected.contains(volume.disk) ? "ejected"
                            : volume.disk == m_ejecting     ? "ejecting"
                            : volume.target.empty()         ? "unmounted"
                                                            : "mounted";
        lines.push_back("volume\t" + volume.id + "\t" + volume.name + "\t" + state + "\t" +
                        (volume.target.empty() ? "-" : volume.target));
    }
    return lines;
}

// Çıkarılmadan çekilen diskin bağlaması ve boş kalan klasörler
void DiskService::cleanUp()
{
    std::set<std::string> alive;
    for (const std::string &disk : listDirectory("/sys/block")) {
        alive.insert(readTrimmed("/sys/block/" + disk + "/dev"));
        for (const std::string &entry : listDirectory("/sys/block/" + disk))
            alive.insert(readTrimmed("/sys/block/" + disk + "/" + entry + "/dev"));
    }
    std::set<std::string> used;
    for (const MountEntry &entry : mounts()) {
        if (!insideMedia(entry.target))
            continue;
        if (alive.contains(entry.device)) {
            used.insert(entry.target);
            continue;
        }
        say("çıkarılmadan çekildi: " + entry.target);
        umount2(entry.target.c_str(), MNT_DETACH);
    }
    for (const std::string &name : listDirectory(mediaDirectory)) {
        const std::string path = std::string(mediaDirectory) + "/" + name;
        if (!used.contains(path))
            rmdir(path.c_str());
    }
    std::erase_if(m_ejected, [](const std::string &disk) {
        return access(("/sys/block/" + disk).c_str(), F_OK) != 0 ||
               readTrimmed("/sys/block/" + disk + "/size") == "0";
    });
}

void DiskService::refresh()
{
    cleanUp();
    m_volumes = findVolumes();
    publish();
}

// Durum değiştiyse abonelere gönderir
void DiskService::publish()
{
    std::vector<std::string> current = status();
    if (current != m_lastStatus) {
        m_lastStatus = std::move(current);
        m_control.broadcast(m_lastStatus);
    }
}

std::string DiskService::mountVolume(const std::string &id, uid_t uid)
{
    m_volumes = findVolumes();
    const auto volume = std::find_if(m_volumes.begin(), m_volumes.end(),
                                     [&](const Volume &item) { return item.id == id; });
    if (volume == m_volumes.end())
        return "Bellek artık takılı değil.";
    if (!volume->target.empty())
        return {};
    if (volume->disk == m_ejecting)
        return "Bellek çıkarılıyor.";
    const passwd *user = getpwuid(uid);
    const MountSettings settings = mountSettings(volume->type, uid, user ? user->pw_gid : 0);
    const std::string name = uniqueName(volume->name, [](const std::string &candidate) {
        return access((std::string(mediaDirectory) + "/" + candidate).c_str(), F_OK) == 0;
    });
    const std::string target = std::string(mediaDirectory) + "/" + name;
    if (mkdir(target.c_str(), 0755) != 0)
        return mountError(errno);
    const std::string device = "/dev/" + id;
    const auto attempt = [&](unsigned long flags) {
        return mount(device.c_str(), target.c_str(), settings.driver.c_str(),
                     MS_NOSUID | MS_NODEV | MS_NOATIME | flags, settings.options.c_str()) == 0;
    };
    // Yazma korumalı bellek ve düzgün kapatılmamış NTFS yalnızca okunur açılır
    if (!attempt(0) && !attempt(MS_RDONLY)) {
        const int code = errno;
        say(id + " bağlanamadı: " + std::strerror(code));
        rmdir(target.c_str());
        return mountError(code);
    }
    say(id + " bağlandı: " + target);
    m_ejected.erase(volume->disk);
    m_owners[id] = uid;
    return {};
}

// Diskin bütün bölümlerini ayırır. Bekleyen yazmalar bitene kadar sürdüğü için ayrı süreçte
// yapılır, istemci cevabı childExited'ten sonra alır.
std::string DiskService::eject(const std::string &id)
{
    if (m_child > 0)
        return "Başka bir bellek çıkarılıyor.";
    m_volumes = findVolumes();
    const auto volume = std::find_if(m_volumes.begin(), m_volumes.end(),
                                     [&](const Volume &item) { return item.id == id; });
    if (volume == m_volumes.end())
        return "Bellek artık takılı değil.";
    std::vector<std::string> targets;
    for (const Volume &item : m_volumes) {
        if (item.disk == volume->disk && !item.target.empty())
            targets.push_back(item.target);
    }
    const pid_t child = fork();
    if (child < 0)
        return std::string("Bellek çıkarılamadı: ") + std::strerror(errno);
    if (child == 0) {
        for (const std::string &target : targets) {
            if (umount2(target.c_str(), UMOUNT_NOFOLLOW) != 0)
                _exit(errno == EBUSY ? 2 : 1);
        }
        _exit(0);
    }
    m_child = child;
    m_ejecting = volume->disk;
    publish();
    return {};
}

void DiskService::childExited(pid_t pid, int status)
{
    if (pid != m_child)
        return;
    const std::string disk = m_ejecting;
    m_child = -1;
    m_ejecting.clear();
    ControlServer::Reply reply;
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        say(disk + " çıkarıldı");
        m_ejected.insert(disk);
        // Disk aşağıda listeden silinir. Masaüstü "çıkarılabilir" kartını bu durumla gösterir.
        publish();
        // Çekirdek önbelleği boşaltıp diski kapatır ve listeden siler. SD kartlarda yoktur.
        const int fd =
            open(("/sys/block/" + disk + "/device/delete").c_str(), O_WRONLY | O_CLOEXEC);
        if (fd >= 0) {
            if (write(fd, "1", 1) != 1)
                say(disk + " kapatılamadı: " + std::strerror(errno));
            close(fd);
        }
    } else {
        reply.error = WIFEXITED(status) && WEXITSTATUS(status) == 2
                          ? "Bellek kullanılıyor. Üzerindeki dosyaları açık olan uygulamayı kapat."
                          : "Bellek çıkarılamadı.";
        // Diskin önce ayrılan bölümleri geri gelsin
        for (const Volume &volume : findVolumes()) {
            const auto owner = m_owners.find(volume.id);
            if (volume.disk == disk && volume.target.empty() && owner != m_owners.end())
                mountVolume(volume.id, owner->second);
        }
    }
    refresh();
    m_control.complete(reply);
}

void DiskService::unmountAll()
{
    for (const MountEntry &entry : mounts()) {
        if (insideMedia(entry.target) && umount2(entry.target.c_str(), 0) != 0) {
            umount2(entry.target.c_str(), MNT_DETACH);
            sync();
        }
    }
}

// Belleklerin klasörleri ayrı ve paylaşılan bir bağlamadadır: katmanlardaki uygulamalar sonradan
// takılanları da görür, çıkarılınca onlardan da ayrılır (katman/main.cpp)
bool prepareDirectory()
{
    for (const MountEntry &entry : mounts()) {
        if (entry.target == mediaDirectory)
            return true;
    }
    mkdir(mediaDirectory, 0755);
    return mount("tmpfs", mediaDirectory, "tmpfs", MS_NOSUID | MS_NODEV | MS_NOEXEC,
                 "mode=0755,size=1m") == 0 &&
           mount(nullptr, mediaDirectory, nullptr, MS_SHARED, nullptr) == 0;
}

// udev'in işlediği olaylar (grup 2). İçerikleri okunmaz, her biri listeyi yeniler.
int openUdevEvents()
{
    const int fd =
        socket(AF_NETLINK, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
    sockaddr_nl address{};
    address.nl_family = AF_NETLINK;
    address.nl_groups = 2;
    if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0) {
        say(std::string("udev olayları dinlenemiyor: ") + std::strerror(errno));
        return -1;
    }
    return fd;
}

} // namespace

int main()
{
    if (getuid() != 0) {
        std::fprintf(stderr, "ankaros-disks root olarak çalışmalıdır\n");
        return 1;
    }
    sigset_t signals;
    sigemptyset(&signals);
    for (int signal : {SIGCHLD, SIGTERM, SIGINT, SIGHUP, SIGPIPE})
        sigaddset(&signals, signal);
    sigprocmask(SIG_BLOCK, &signals, nullptr);
    const int signalFd = signalfd(-1, &signals, SFD_NONBLOCK | SFD_CLOEXEC);
    const int eventFd = openUdevEvents();
    const int epollFd = epoll_create1(EPOLL_CLOEXEC);
    for (int fd : {signalFd, eventFd}) {
        if (fd < 0)
            continue;
        epoll_event event{};
        event.events = EPOLLIN;
        event.data.fd = fd;
        epoll_ctl(epollFd, EPOLL_CTL_ADD, fd, &event);
    }
    if (!prepareDirectory())
        say(std::string("/run/media hazırlanamadı: ") + std::strerror(errno));

    ControlServer control;
    DiskService service(control);
    bool pending = true;
    mkdir("/run/ankaros", 0755);
    const bool listening = control.listen(
        disksSocketPath, epollFd, [&](const std::vector<std::string> &command, uid_t uid) {
            ControlServer::Reply reply;
            const std::string &name = command[0];
            if (name == "status" || name == "watch") {
                reply.lines = service.status();
                reply.subscribe = name == "watch";
                return reply;
            }
            if ((name != "mount" && name != "eject") || command.size() != 2) {
                reply.error = "bilinmeyen komut: " + name;
                return reply;
            }
            if (!userInGroup(uid, "users")) {
                reply.error = "Diskleri açma yetkiniz yok";
                return reply;
            }
            reply.error =
                name == "mount" ? service.mountVolume(command[1], uid) : service.eject(command[1]);
            reply.deferred = name == "eject" && reply.error.empty();
            pending = true;
            return reply;
        });
    if (!listening) {
        std::fprintf(stderr, "soket açılamadı: %s: %s\n", disksSocketPath, std::strerror(errno));
        return 1;
    }

    for (;;) {
        epoll_event events[16];
        const int count = epoll_wait(epollFd, events, 16, pending ? refreshDelay : -1);
        // Olaylar durulunca yenilenir
        if (count == 0) {
            pending = false;
            service.refresh();
        }
        for (int i = 0; i < count; ++i) {
            const int fd = events[i].data.fd;
            if (fd == eventFd) {
                char buffer[8192];
                // ENOBUFS (kuyruk taştı) da listeyi yeniletir
                while (recv(eventFd, buffer, sizeof buffer, 0) > 0) {
                }
                pending = true;
            } else if (fd == signalFd) {
                signalfd_siginfo info{};
                while (read(signalFd, &info, sizeof info) == sizeof info) {
                    if (info.ssi_signo == SIGCHLD) {
                        int status = 0;
                        pid_t pid;
                        while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
                            service.childExited(pid, status);
                    } else if (info.ssi_signo == SIGTERM || info.ssi_signo == SIGINT) {
                        service.unmountAll();
                        return 0;
                    }
                }
            } else {
                control.handle(fd);
            }
        }
    }
}
