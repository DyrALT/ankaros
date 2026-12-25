// ankaros-updates: sistem güncellemeleri (docs/guncelleme.md, karar 0029).
//
// Yeni sürümü günde bir kez denetler, indirir ve ankaros-guncelle'ye kurdurur. Durumu
// /run/ankaros/updates.sock'a abone olan istemciler (Ayarlar, masaüstündeki kart) gösterir. Ağ ve
// disk işleri ayrı süreçlerdedir, aynı anda biri çalışır.
#include "config.h"
#include "control.h"
#include "protocol.h"
#include "updatestate.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

using namespace ankaros;

namespace {

constexpr const char *stateDirectory = "/var/lib/ankaros/guncelleme/";
constexpr const char *tool = "/usr/sbin/ankaros-guncelle";
constexpr const char *downloader = "/usr/libexec/ankaros/guncelleme-indir";
// Açılışta masaüstü ve ağ hazırlansın diye beklenir
constexpr time_t firstCheckDelay = 60;
constexpr time_t checkInterval = 24 * 60 * 60;
constexpr time_t retryInterval = 30 * 60;
constexpr time_t statusRetry = 3;

void say(const std::string &message)
{
    std::printf("ankaros-updates: %s\n", message.c_str());
    std::fflush(stdout);
}

time_t monotonic()
{
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec;
}

std::string stateFile(const std::string &name)
{
    std::string text;
    readFile(stateDirectory + name, text);
    return std::string(trim(text));
}

bool writeStateFile(const std::string &name, const std::string &text)
{
    mkdir(stateDirectory, 0700);
    const std::string path = stateDirectory + name;
    const int fd = open((path + ".tmp").c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    const bool written =
        write(fd, text.data(), text.size()) == static_cast<ssize_t>(text.size()) && fsync(fd) == 0;
    close(fd);
    return written && rename((path + ".tmp").c_str(), path.c_str()) == 0;
}

class UpdateService
{
public:
    explicit UpdateService(ControlServer &control)
        : m_control(control)
    {
        utsname machine{};
        uname(&machine);
        m_manifestName = std::string("ankaros-") + machine.machine + ".guncelleme";
        m_automatic = stateFile("kendiliginden") != "hayir";
        m_nextCheck = monotonic() + firstCheckDelay;
        readManifest();
        run(Task::Status, {tool, "durum"});
    }

    std::vector<std::string> status() const;
    std::string check();
    std::string download();
    std::string cancel();
    std::string goBack();
    std::string setAutomatic(bool automatic);
    // "Güncellendi" bildirimi görüldü
    std::string acknowledge();
    void childExited(pid_t pid, int status);
    void tick();
    // tick() için en çok bekleme (ms)
    int timeout() const;
    void stop();

private:
    enum class Task
    {
        None,
        Status,
        Check,
        Download,
        Install,
        Back
    };

    void run(Task task, const std::vector<std::string> &arguments);
    void readManifest();
    void noteVersion();
    void publish() { m_control.broadcast(status()); }
    std::string currentState() const;
    bool available() const { return m_manifest.valid() && isNewer(m_manifest.version, version()); }
    std::string value(const char *key) const
    {
        const auto found = m_status.find(key);
        return found == m_status.end() ? std::string() : found->second;
    }
    std::string version() const { return value("surum"); }
    bool supported() const { return value("destek") == "evet"; }
    bool pending() const { return value("bekleyen") == "evet"; }
    std::string imagePath() const { return stateDirectory + m_manifest.file; }
    long long downloaded() const;
    // Çocuğun çıktısını okur (en çok son 4 KB'ı saklanır)
    void drain();

    ControlServer &m_control;
    std::string m_manifestName;
    UpdateManifest m_manifest;
    std::map<std::string, std::string> m_status; // ankaros-guncelle durum
    Task m_task = Task::None;
    pid_t m_pid = -1;
    int m_output = -1;
    std::string m_text;
    std::string m_error;
    std::string m_updated; // bildirimi görülmemiş yeni sürüm
    bool m_offline = false;
    bool m_automatic = true;
    bool m_userCheck = false; // denetimi kullanıcı istedi: ulaşılamazsa söylenir
    bool m_cancelled = false;
    time_t m_nextCheck = 0;
    time_t m_statusAt = 0; // durum okunamadıysa yeniden denenecek an
};

void UpdateService::run(Task task, const std::vector<std::string> &arguments)
{
    int pipeFds[2] = {-1, -1};
    if (pipe2(pipeFds, O_CLOEXEC) != 0)
        return;
    const pid_t pid = fork();
    if (pid == 0) {
        setpgid(0, 0);
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        dup2(open("/dev/null", O_RDONLY), STDIN_FILENO);
        dup2(pipeFds[1], STDOUT_FILENO);
        dup2(pipeFds[1], STDERR_FILENO);
        std::vector<char *> argv;
        for (const std::string &argument : arguments)
            argv.push_back(const_cast<char *>(argument.c_str()));
        argv.push_back(nullptr);
        execv(argv[0], argv.data());
        _exit(127);
    }
    close(pipeFds[1]);
    if (pid < 0) {
        close(pipeFds[0]);
        return;
    }
    setpgid(pid, pid);
    fcntl(pipeFds[0], F_SETFL, O_NONBLOCK);
    m_output = pipeFds[0];
    m_text.clear();
    m_task = task;
    m_pid = pid;
}

void UpdateService::drain()
{
    char buffer[1024];
    ssize_t n;
    while (m_output >= 0 && (n = read(m_output, buffer, sizeof buffer)) > 0) {
        m_text.append(buffer, static_cast<size_t>(n));
        if (m_text.size() > 4096)
            m_text.erase(0, m_text.size() - 4096);
    }
}

void UpdateService::readManifest()
{
    std::string text;
    m_manifest =
        readFile(stateDirectory + m_manifestName, text) ? parseManifest(text) : UpdateManifest();
}

long long UpdateService::downloaded() const
{
    struct stat info = {};
    if (stat((imagePath() + ".yarim").c_str(), &info) == 0 || stat(imagePath().c_str(), &info) == 0)
        return info.st_size;
    return 0;
}

std::string UpdateService::currentState() const
{
    if (!supported())
        return m_status.empty() ? "checking" : "unsupported";
    if (m_task == Task::Check)
        return "checking";
    if (m_task == Task::Download)
        return "downloading";
    if (m_task == Task::Install || m_task == Task::Back)
        return "preparing";
    if (pending())
        return "ready";
    if (!m_error.empty())
        return "error";
    if (m_offline)
        return "offline";
    if (!available())
        return "current";
    return value("acilamadi") == m_manifest.version ? "failed" : "available";
}

// update, durum, çalışan sürüm, yeni sürüm, inen, toplam, son denetim, önceki sürüm, kendiliğinden
// indir (yes, no), yeni geçilen sürüm, hata. Ardından her yenilik için bir "note" satırı.
std::vector<std::string> UpdateService::status() const
{
    const std::string state = currentState();
    // Hazır olan, elle dönülecek eski sürüm de olabilir
    const std::string next = state == "ready" || m_task == Task::Back ? value("oteki")
                             : available()                            ? m_manifest.version
                                                                      : "";
    std::string line = "update\t" + state + '\t' + version() + '\t' + next + '\t' +
                       std::to_string(state == "downloading" ? downloaded() : 0) + '\t' +
                       std::to_string(m_manifest.size) + '\t' + stateFile("denetlendi") + '\t' +
                       (pending() ? "" : value("oteki")) + '\t' + (m_automatic ? "yes" : "no") +
                       '\t' + m_updated + '\t' + m_error;
    std::vector<std::string> lines = {line};
    // Yeni sürümün, yoksa çalışan sürümün yenilikleri
    if (m_manifest.valid() && (available() || m_manifest.version == version())) {
        for (const std::string &note : m_manifest.notes)
            lines.push_back("note\t" + note);
    }
    return lines;
}

std::string UpdateService::check()
{
    if (!supported())
        return "Bu sistem buradan güncellenemez";
    if (m_task != Task::None)
        return "Başka bir işlem sürüyor";
    m_userCheck = true;
    m_error.clear();
    m_offline = false;
    run(Task::Check, {downloader, "denetle"});
    publish();
    return {};
}

std::string UpdateService::download()
{
    if (m_task != Task::None)
        return "Başka bir işlem sürüyor";
    if (!supported() || !available() || pending())
        return "Kurulacak bir güncelleme yok";
    m_error.clear();
    m_offline = false;
    m_cancelled = false;
    run(Task::Download, {downloader, "indir", m_manifest.file});
    publish();
    return {};
}

std::string UpdateService::cancel()
{
    if (m_task != Task::Download)
        return "Süren bir indirme yok";
    m_cancelled = true;
    kill(-m_pid, SIGTERM);
    return {};
}

std::string UpdateService::goBack()
{
    if (m_task != Task::None)
        return "Başka bir işlem sürüyor";
    if (!supported() || pending() || value("oteki").empty())
        return "Dönülecek bir sürüm yok";
    m_error.clear();
    run(Task::Back, {tool, "geri-don"});
    publish();
    return {};
}

std::string UpdateService::setAutomatic(bool automatic)
{
    if (!writeStateFile("kendiliginden", automatic ? "evet\n" : "hayir\n"))
        return "Ayar kaydedilemedi";
    m_automatic = automatic;
    publish();
    return {};
}

std::string UpdateService::acknowledge()
{
    if (!m_updated.empty() && !writeStateFile("gorulen", version() + '\n'))
        return "Kaydedilemedi";
    m_updated.clear();
    publish();
    return {};
}

// Son görülenden yeni bir sürüm çalışıyorsa bildirilir. İlk kurulumda ve geri dönüşte yalnızca
// yazılır.
void UpdateService::noteVersion()
{
    const std::string seen = stateFile("gorulen");
    if (!supported() || seen == version())
        return;
    if (!seen.empty() && isNewer(version(), seen))
        m_updated = version();
    else
        writeStateFile("gorulen", version() + '\n');
}

void UpdateService::childExited(pid_t pid, int status)
{
    if (pid != m_pid)
        return;
    drain();
    close(m_output);
    m_output = -1;
    m_pid = -1;
    const Task task = m_task;
    m_task = Task::None;
    const int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    // ankaros-guncelle'nin son satırı kullanıcıya gösterilebilir bir iletidir
    std::string message(trim(m_text));
    if (const size_t end = message.rfind('\n'); end != std::string::npos)
        message.erase(0, end + 1);
    if (code != 0 && !m_cancelled)
        say(message.empty() ? "iş başarısız, kod " + std::to_string(code) : message);

    switch (task) {
    case Task::Status:
        if (code == 0) {
            m_status = parseStatus(m_text);
            m_statusAt = 0;
            noteVersion();
        } else {
            m_statusAt = monotonic() + statusRetry; // ör. açılış denetimi kilidi tutuyor
        }
        break;
    case Task::Check: {
        const bool asked = std::exchange(m_userCheck, false);
        m_nextCheck = monotonic() + (code == 0 || code == 4 ? checkInterval : retryInterval);
        if (code == 0)
            readManifest();
        else if (code == 4)
            writeStateFile("denetlendi", std::to_string(time(nullptr)) + '\n');
        else if (code == 3)
            m_error = "Güncellemenin imzası geçersiz";
        else
            m_offline = asked;
        // Açılamayan ya da kullanıcının geri döndüğü sürüm kendiliğinden yeniden kurulmaz
        if (code == 0 && m_automatic && available() && !pending() &&
            m_manifest.version != value("acilamadi") &&
            m_manifest.version != stateFile("vazgecilen")) {
            download();
            return;
        }
        break;
    }
    case Task::Download:
        if (std::exchange(m_cancelled, false))
            break;
        if (code == 0) {
            run(Task::Install, {tool, "kur", stateDirectory + m_manifestName});
        } else if (code == 5) {
            m_error = "Diskte yer yok";
        } else {
            m_offline = true;
            m_nextCheck = std::min(m_nextCheck, monotonic() + retryInterval);
        }
        break;
    case Task::Install:
        // Kurulan imaj bir daha gerekmez, bozuk olan baştan inmeli
        unlink(imagePath().c_str());
        if (code != 0)
            m_error = message;
        run(Task::Status, {tool, "durum"});
        break;
    case Task::Back:
        if (code == 0)
            writeStateFile("vazgecilen", version() + '\n');
        else
            m_error = message;
        run(Task::Status, {tool, "durum"});
        break;
    case Task::None:
        break;
    }
    publish();
}

void UpdateService::tick()
{
    drain();
    const time_t now = monotonic();
    if (m_task == Task::Download) {
        publish();
    } else if (m_task == Task::None && m_statusAt != 0 && now >= m_statusAt) {
        run(Task::Status, {tool, "durum"});
    } else if (m_task == Task::None && supported() && !pending() && now >= m_nextCheck) {
        run(Task::Check, {downloader, "denetle"});
        publish();
    }
}

int UpdateService::timeout() const
{
    if (m_task != Task::None || m_statusAt != 0)
        return 1000;
    if (!supported() || pending())
        return -1;
    const time_t remaining = m_nextCheck - monotonic();
    return static_cast<int>(std::max<time_t>(remaining, 1)) * 1000;
}

void UpdateService::stop()
{
    if (m_pid > 0) {
        kill(-m_pid, SIGTERM);
        waitpid(m_pid, nullptr, 0);
    }
}

} // namespace

int main()
{
    if (getuid() != 0) {
        std::fprintf(stderr, "ankaros-updates root olarak çalışmalıdır\n");
        return 1;
    }
    sigset_t signals;
    sigemptyset(&signals);
    for (int signal : {SIGCHLD, SIGTERM, SIGINT, SIGHUP, SIGPIPE})
        sigaddset(&signals, signal);
    sigprocmask(SIG_BLOCK, &signals, nullptr);
    const int signalFd = signalfd(-1, &signals, SFD_NONBLOCK | SFD_CLOEXEC);
    const int epollFd = epoll_create1(EPOLL_CLOEXEC);
    epoll_event event{};
    event.events = EPOLLIN;
    event.data.fd = signalFd;
    epoll_ctl(epollFd, EPOLL_CTL_ADD, signalFd, &event);

    ControlServer control;
    UpdateService service(control);
    mkdir("/run/ankaros", 0755);
    const bool listening = control.listen(
        updatesSocketPath, epollFd, [&](const std::vector<std::string> &command, uid_t uid) {
            ControlServer::Reply reply;
            const std::string &name = command[0];
            if ((name == "status" || name == "watch") && command.size() == 1) {
                reply.lines = service.status();
                reply.subscribe = name == "watch";
                return reply;
            }
            if (!userInGroup(uid, "users"))
                reply.error = "Sistemi güncelleme yetkiniz yok";
            else if (name == "check" && command.size() == 1)
                reply.error = service.check();
            else if (name == "download" && command.size() == 1)
                reply.error = service.download();
            else if (name == "cancel" && command.size() == 1)
                reply.error = service.cancel();
            else if (name == "back" && command.size() == 1)
                reply.error = service.goBack();
            else if (name == "acknowledge" && command.size() == 1)
                reply.error = service.acknowledge();
            else if (name == "automatic" && command.size() == 2 &&
                     (command[1] == "yes" || command[1] == "no"))
                reply.error = service.setAutomatic(command[1] == "yes");
            else
                reply.error = "bilinmeyen komut: " + name;
            return reply;
        });
    if (!listening) {
        std::fprintf(stderr, "soket açılamadı: %s: %s\n", updatesSocketPath, std::strerror(errno));
        return 1;
    }

    for (;;) {
        epoll_event events[16];
        const int count = epoll_wait(epollFd, events, 16, service.timeout());
        if (count == 0)
            service.tick();
        for (int i = 0; i < count; ++i) {
            if (events[i].data.fd != signalFd) {
                control.handle(events[i].data.fd);
                continue;
            }
            signalfd_siginfo info{};
            while (read(signalFd, &info, sizeof info) == sizeof info) {
                if (info.ssi_signo == SIGCHLD) {
                    int status = 0;
                    pid_t pid;
                    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
                        service.childExited(pid, status);
                } else if (info.ssi_signo == SIGTERM || info.ssi_signo == SIGINT) {
                    service.stop();
                    return 0;
                }
            }
        }
    }
}
