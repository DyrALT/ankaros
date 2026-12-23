// ankaros-apps: paketleri uyumluluk katmanlarına kurar ve kaldırır, uygulama listesini günceller
// (docs/katmanlar.md, karar 0016). Root olarak çalışır. Paket betikleri katmanda root olarak
// çalıştığı için kurma ve kaldırma kullanıcının şifresini ister. İşi ayrı bir alt süreç yapar,
// servis o sırada ilerlemeyi izleyenlere (Paket Merkezi) yayınlar. Aynı anda tek iş çalışır.
#include "accounts.h"
#include "appicon.h"
#include "appimage.h"
#include "appstore.h"
#include "control.h"
#include "layer.h"
#include "progress.h"
#include "protocol.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <sstream>
#include <string>
#include <sys/epoll.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
#include <vector>

using namespace ankaros;

namespace {

constexpr const char *registryPath = "/var/lib/ankaros/kurulu.tsv";
constexpr const char *catalogPath = "/var/lib/ankaros/uygulamalar.json";
constexpr const char *iconDirectory = "/var/lib/ankaros/simgeler";
// Seçilmiş uygulamalar (docs/paket-merkezi.md). ankaros-shell paketi kurar, yoksa yalnızca paket
// adları kullanılabilir.
constexpr const char *storePath = "/usr/share/ankaros/magaza.tsv";
constexpr size_t maxDesktopSize = 64 * 1024;
constexpr const char *logPath = "/var/log/ankaros-apps.log";
const std::string logHint = std::string(" (ayrıntı: ") + logPath + ")";

std::string readFile(const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// Geçici dosyaya yazıp yerine taşır: AppCatalog dosyayı izler, yarım dosya okumamalı. O_EXCL ve
// O_NOFOLLOW: önceden konmuş bir bağlantıya yazılmaz.
bool writeFile(const std::string &path, const std::string &text)
{
    const std::string temporary = path + ".yeni";
    unlink(temporary.c_str());
    const int fd =
        open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0)
        return false;
    const bool ok = write(fd, text.data(), text.size()) == static_cast<ssize_t>(text.size());
    close(fd);
    if (ok && rename(temporary.c_str(), path.c_str()) == 0)
        return true;
    unlink(temporary.c_str());
    return false;
}

// Alt sürecin (işi yapan) servise yazdığı satırlar: asama, satir, hata, gecici. Serviste -1'dir.
int reportFd = -1;

void report(const std::string &line)
{
    const std::string text = line + '\n';
    if (reportFd >= 0 && write(reportFd, text.data(), text.size()) < 0)
        fprintf(stderr, "ilerleme bildirilemedi: %s\n", strerror(errno));
}

// İşin aşamaları. Yüzde bilinmiyorsa -1'dir.
class Stages
{
public:
    explicit Stages(int total)
        : m_total(total)
    {}
    // stoppable: bu aşama yarıda kesilebilir (indirme). Paket kurulurken kesmek katmanı bozabilir,
    // o sırada durdurma sinyali yok sayılır. Çalıştırılan programlar da bunu devralır.
    void next(const std::string &label, bool stoppable)
    {
        ++m_step;
        m_label = label;
        m_percent = -1;
        m_stoppable = stoppable;
        signal(SIGTERM, stoppable ? SIG_DFL : SIG_IGN);
        send();
    }
    // Aşama sürerken yapılan iş değişti
    void relabel(const std::string &label) { relabel(label, m_stoppable); }
    void relabel(const std::string &label, bool stoppable)
    {
        --m_step;
        next(label, stoppable);
    }
    void percent(int value)
    {
        if (value == m_percent)
            return;
        m_percent = value;
        send();
    }

private:
    void send() const
    {
        report("asama\t" + m_label + '\t' + std::to_string(m_percent) + '\t' +
               std::to_string(m_step) + '\t' + std::to_string(m_total) + '\t' +
               (m_stoppable ? "1" : "0"));
    }

    std::string m_label;
    int m_step = 0;
    int m_total = 0;
    int m_percent = -1;
    bool m_stoppable = false;
};

int waitFor(pid_t pid)
{
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// Komutu başlatır. output >= 0 ise standart çıktı oraya, yoksa günlüğe gider. mergeErrors: standart
// hata da output'a gider.
pid_t start(const std::vector<std::string> &arguments, int output, bool mergeErrors)
{
    const pid_t pid = fork();
    if (pid != 0)
        return pid;
    const int null = open("/dev/null", O_RDONLY);
    dup2(null, STDIN_FILENO);
    const int log = open(logPath, O_WRONLY | O_CREAT | O_APPEND, 0640);
    dup2(output >= 0 ? output : log, STDOUT_FILENO);
    dup2(output >= 0 && mergeErrors ? output : log, STDERR_FILENO);
    std::vector<char *> argv;
    for (const std::string &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);
    execvp(argv[0], argv.data());
    _exit(127);
}

// Komutu çalıştırır, çıktısı günlüğe (output verilmişse oraya) gider. Çıkış kodunu döner.
int run(const std::vector<std::string> &arguments, std::string *output = nullptr)
{
    int pipeFds[2] = {-1, -1};
    if (output && pipe2(pipeFds, O_CLOEXEC) != 0)
        return -1;
    const pid_t pid = start(arguments, pipeFds[1], false);
    if (output) {
        close(pipeFds[1]);
        char buffer[4096];
        ssize_t n;
        while (pid > 0 && (n = read(pipeFds[0], buffer, sizeof buffer)) > 0)
            output->append(buffer, static_cast<size_t>(n));
        close(pipeFds[0]);
    }
    return pid > 0 ? waitFor(pid) : -1;
}

// Komutu çalıştırır, çıktısını satır satır verir (curl'ün çubuğu gibi \r ile yenilenen satırlar da
// ayrı sayılır). onLine satırı ilerleme olarak tanırsa true döner, diğer satırlar günlüğe yazılır.
// keepGoing verilmişse yarım saniyede bir sorulur, false dönerse komut öldürülür.
int runWatched(const std::vector<std::string> &arguments,
               const std::function<bool(const std::string &)> &onLine,
               const std::function<bool()> &keepGoing = {})
{
    int pipeFds[2] = {-1, -1};
    if (pipe2(pipeFds, O_CLOEXEC) != 0)
        return -1;
    const pid_t pid = start(arguments, pipeFds[1], true);
    close(pipeFds[1]);
    const int log = open(logPath, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0640);
    std::string line;
    auto flush = [&] {
        if (!line.empty() && !onLine(line)) {
            line += '\n';
            if (write(log, line.data(), line.size()) < 0)
                fprintf(stderr, "günlüğe yazılamadı: %s\n", strerror(errno));
        }
        line.clear();
    };
    char buffer[4096];
    ssize_t n;
    while (pid > 0) {
        if (keepGoing) {
            if (!keepGoing()) {
                kill(pid, SIGKILL);
                break;
            }
            pollfd ready = {pipeFds[0], POLLIN, 0};
            if (poll(&ready, 1, 500) == 0)
                continue;
        }
        if ((n = read(pipeFds[0], buffer, sizeof buffer)) <= 0)
            break;
        for (ssize_t i = 0; i < n; ++i) {
            if (buffer[i] == '\n' || buffer[i] == '\r')
                flush();
            else
                line += buffer[i];
        }
    }
    flush();
    close(log);
    close(pipeFds[0]);
    return pid > 0 ? waitFor(pid) : -1;
}

std::vector<std::string> inLayer(const LayerInfo &layer, std::vector<std::string> arguments)
{
    std::vector<std::string> command = {"ankaros-katman", layer.name, "--"};
    // Paket betikleri soru sormasın: cevaplayacak kimse yok, kurulum sonsuza kadar beklerdi (ör. VS
    // Code'un "Microsoft deposu eklensin mi?" sorusu). debconf varsayılan cevabı kullanır.
    if (usesApt(layer))
        command.insert(command.end(), {"env", "DEBIAN_FRONTEND=noninteractive"});
    command.insert(command.end(), arguments.begin(), arguments.end());
    return command;
}

int runInLayer(const LayerInfo &layer, const std::vector<std::string> &arguments,
               std::string *output = nullptr)
{
    return run(inLayer(layer, arguments), output);
}

// Katmanın paket yöneticisini (apt-get ya da dnf) çalıştırır, yüzdesini aşamaya yazar
int runManager(const LayerInfo &layer, const std::vector<std::string> &arguments, Stages &stages)
{
    const bool deb = usesApt(layer);
    std::vector<std::string> command = {"dnf", "-y"};
    // Değişmiş bir ayar dosyası için dpkg soru sormaz, kullanıcınınkini korur (rpm hiç sormaz)
    if (deb)
        command = {"apt-get",
                   "-y",
                   "-q",
                   "-o",
                   "APT::Status-Fd=1",
                   "-o",
                   "Dpkg::Options::=--force-confdef",
                   "-o",
                   "Dpkg::Options::=--force-confold"};
    command.insert(command.end(), arguments.begin(), arguments.end());
    return runWatched(inLayer(layer, command), [&](const std::string &line) {
        const std::optional<int> percent = deb ? aptPercent(line) : dnfPercent(line);
        if (percent)
            stages.percent(*percent);
        // apt'nin durum satırları yalnızca ilerleme içindir, dnf'ninkiler paket adlarını da taşır
        return deb && percent.has_value();
    });
}

std::string downloadOnly(const LayerInfo &layer)
{
    return usesApt(layer) ? "--download-only" : "--downloadonly";
}

// Yarıda kalmış bir kurulumu (ör. bilgisayar kapandı) tamamlar, yoksa apt çalışmaz. dnf'de
// gerekmez.
bool repair(const LayerInfo &layer)
{
    return !usesApt(layer) || runInLayer(layer, {"dpkg", "--configure", "-a"}) == 0;
}

// Paket listesini yeniler. dnf bunu gerektiğinde kendisi yapar.
bool refreshLists(const LayerInfo &layer)
{
    return !usesApt(layer) || runInLayer(layer, {"apt-get", "update", "-q"}) == 0;
}

std::string packageNameOf(const LayerInfo &layer, const std::string &file)
{
    std::string name;
    if (usesApt(layer))
        runInLayer(layer, {"dpkg-deb", "-f", file, "Package"}, &name);
    else
        runInLayer(layer, {"rpm", "-qp", "--qf", "%{NAME}\\n", file}, &name);
    while (!name.empty() && (name.back() == '\n' || name.back() == '\r'))
        name.pop_back();
    return name;
}

std::string layerDirectory(const LayerInfo &layer)
{
    return std::filesystem::path(layerRoot(layer.name)).parent_path().string();
}

bool layerInstalled(const LayerInfo &layer)
{
    return access((layerRoot(layer.name) + "/usr/bin").c_str(), F_OK) == 0;
}

int installLayer(const LayerInfo &layer, Stages &stages)
{
    stages.next(std::string(layer.title) + " indiriliyor", true);
    return runWatched({"ank", "katman", "kur", layer.name}, [&](const std::string &line) {
        if (line == "Açılıyor...")
            stages.relabel(std::string(layer.title) + " açılıyor");
        else if (line == "Hazırlanıyor...")
            stages.relabel(std::string(layer.title) + " hazırlanıyor", false);
        else if (line == "Wine indiriliyor...")
            stages.relabel("Wine indiriliyor");
        else if (line == "Wine kuruluyor...")
            stages.relabel("Wine kuruluyor", false);
        const std::optional<int> percent = curlPercent(line);
        if (percent)
            stages.percent(*percent);
        return percent.has_value();
    });
}

// Katmanın boyutunu (KiB) yanına yazar: hesaplamak saniyeler sürer, her açılışta yapılmaz
void saveLayerSize(const LayerInfo &layer)
{
    std::string size;
    if (run({"du", "-sk", layerRoot(layer.name)}, &size) == 0)
        writeFile(layerDirectory(layer) + "/boyut",
                  size.substr(0, size.find_first_of("\t ")) + '\n');
}

std::vector<InstalledApp> loadRegistry()
{
    return parseInstalled(readFile(registryPath));
}

bool saveRegistry(const std::vector<InstalledApp> &apps)
{
    return writeFile(registryPath, formatInstalled(apps)) &&
           writeFile(catalogPath, formatCatalog(apps));
}

// Katmandaki simgeyi veri diskine kopyalar ve yolunu döner. Simge yoksa, güvenli değilse ya da
// yazılamazsa boş döner (uygulama simgesiz kurulur).
std::string storeIcon(const LayerInfo &layer, const std::string &package, const std::string &id,
                      const std::optional<IconFile> &file)
{
    if (!file)
        return {};
    if (mkdir(iconDirectory, 0755) != 0 && errno != EEXIST) {
        fprintf(stderr, "simge klasörü açılamadı: %s: %s\n", iconDirectory, strerror(errno));
        return {};
    }
    // Aynı adlı paket iki katmanda da kurulu olabilir
    const std::string owner = usesApt(layer) ? package : std::string(layer.name) + '-' + package;
    const std::string path =
        std::string(iconDirectory) + '/' + iconFileName(owner, id, file->extension);
    if (!writeFile(path, file->data)) {
        fprintf(stderr, "simge yazılamadı: %s: %s\n", path.c_str(), strerror(errno));
        return {};
    }
    return path;
}

// Kaydın simge dosyasını siler. Yalnızca simge klasöründeki tek bileşenli dosya adları silinir.
void removeIcon(const std::string &icon)
{
    const std::string directory = std::string(iconDirectory) + '/';
    if (icon.starts_with(directory) &&
        safeIconFile(std::string_view(icon).substr(directory.size())))
        unlink(icon.c_str());
}

// Kayıtlar değişip kaydedildikten sonra, artık hiçbir kayıtta olmayan eski simgeleri siler
void removeUnusedIcons(const std::vector<InstalledApp> &oldApps,
                       const std::vector<InstalledApp> &newApps)
{
    for (const InstalledApp &old : oldApps) {
        const bool used = std::any_of(newApps.begin(), newApps.end(), [&](const InstalledApp &app) {
            return app.icon == old.icon;
        });
        if (!old.icon.empty() && !used)
            removeIcon(old.icon);
    }
}

// Paketin .desktop dosyalarından kayıtlar, owner paketinin adına. Gizli ve uygulama olmayanlar
// atlanır.
void readDesktopFiles(const LayerInfo &layer, const std::string &package, const std::string &owner,
                      std::vector<InstalledApp> &apps)
{
    std::string files;
    if (usesApt(layer))
        runInLayer(layer, {"dpkg", "-L", package}, &files);
    else
        runInLayer(layer, {"rpm", "-ql", package}, &files);
    std::stringstream lines(files);
    const std::string directory = "/usr/share/applications/";
    const std::string suffix = ".desktop";
    for (std::string line; std::getline(lines, line);) {
        if (!line.starts_with(directory) || !line.ends_with(suffix))
            continue;
        const std::string id =
            line.substr(directory.size(), line.size() - directory.size() - suffix.size());
        if (id.find('/') != std::string::npos)
            continue;
        // Katmanın dosyası: bağlantı izlenmez, boyut sınırlıdır
        const std::optional<std::string> desktop =
            readRootFile(layerRoot(layer.name), line, maxDesktopSize);
        if (!desktop)
            continue;
        const DesktopEntry entry = parseDesktopEntry(*desktop);
        InstalledApp app = makeInstalledApp(owner, layer.name, id, entry);
        if (app.name.empty())
            continue;
        app.icon = storeIcon(layer, owner, id, readIcon(layerRoot(layer.name), entry.icon));
        apps.push_back(std::move(app));
    }
}

// Paketin .desktop dosyalarından kayıtlar. Hiç uygulaması yoksa yine de bir kayıt döner, paket
// listede görünsün ve kaldırılabilsin.
std::vector<InstalledApp> readPackageApps(const LayerInfo &layer,
                                          const std::vector<std::string> &packages)
{
    const std::string &owner = packages.front();
    std::vector<InstalledApp> apps;
    for (const std::string &package : packages)
        readDesktopFiles(layer, package, owner, apps);
    if (apps.empty())
        apps.push_back({owner, layer.name, "", "", {}, ""});
    return apps;
}

std::string unsupported(PackageKind kind)
{
    switch (kind) {
    case PackageKind::Exe:
        return "Windows programları root yetkisiyle kurulmaz, ankaros-windows ile açılır";
    default:
        return "Bilinmeyen paket türü, .deb, .rpm ve AppImage kurulur";
    }
}

// Paketi geçici bir klasöre kopyalar: katman ankaros'tan yalnızca /tmp'yi görür
std::string copyToTemporary(const std::string &path, const std::string &name,
                            std::string &directory)
{
    char pattern[] = "/tmp/ankaros-kur-XXXXXX";
    if (!mkdtemp(pattern))
        return "Geçici klasör oluşturulamadı";
    directory = pattern;
    report("gecici\t" + directory);
    // apt paketleri ayrı bir kullanıcıyla da okur
    chmod(directory.c_str(), 0755);
    const std::string target = directory + '/' + name;
    std::error_code error;
    std::filesystem::copy_file(path, target, error);
    if (error)
        return "Paket okunamadı: " + path;
    chmod(target.c_str(), 0644);
    return {};
}

// Kurulabilir mi: iş başlamadan, şifre denetiminden sonra bakılır. Boş dize: kurulabilir.
std::string packageProblem(const std::string &path)
{
    struct stat info = {};
    if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
        return "Dosya bulunamadı: " + path;
    const PackageKind kind = packageKind(path);
    return layerFor(kind) && kind != PackageKind::Exe ? "" : unsupported(kind);
}

// Aşağıdaki işler alt süreçte çalışır. Hata mesajını döner, başarılıysa boş.

// Paketin kayıtlarını yenileriyle değiştirir, kullanıcıya yazılacak satırları bildirir
std::string registerApps(const LayerInfo &layer, const std::string &package,
                         std::vector<InstalledApp> added)
{
    std::vector<InstalledApp> apps = loadRegistry();
    const std::vector<InstalledApp> before = apps;
    std::erase_if(apps, [&](const InstalledApp &app) {
        return app.package == package && app.layer == layer.name;
    });
    makeNamesUnique(added, apps, layer.title);
    for (const InstalledApp &app : added) {
        apps.push_back(app);
        report("satir\t" + package + '\t' + app.name);
    }
    if (!saveRegistry(apps)) {
        removeUnusedIcons(apps, before);
        return "Uygulama listesi yazılamadı";
    }
    removeUnusedIcons(before, apps);
    saveLayerSize(layer);
    return {};
}

std::string installCopied(const LayerInfo &layer, const std::string &target, Stages &stages)
{
    const std::string package = packageNameOf(layer, target);
    if (!validPackageName(package, layer.kind))
        return "Geçerli bir paket değil";
    // Bu ek AppImage'lara ayrılmıştır, kaldırırken nasıl kurulduğunu belirler
    if (isAppImagePackage(package))
        return "Bu adla paket kurulamaz: " + package;

    stages.next("Hazırlanıyor", false);
    if (!repair(layer))
        return "Yarım kalan kurulum tamamlanamadı" + logHint;
    stages.next("İndiriliyor", true);
    // Eskimiş listeyle depoda artık olmayan sürümler istenir. İnternet yoksa eldeki listeyle
    // denenir.
    refreshLists(layer);
    if (runManager(layer, {"install", downloadOnly(layer), target}, stages) != 0)
        return "Paket ya da bağımlılıkları indirilemedi" + logHint;
    stages.next("Kuruluyor", false);
    if (runManager(layer, {"install", target}, stages) != 0)
        return "Paket kurulamadı" + logHint;

    return registerApps(layer, package, readPackageApps(layer, {package}));
}

// AppImage'ların sistemde hazır beklediği, içlerinde taşımadığı kütüphaneler (AppImage projesinin
// excludelist'i ve Electron'un istedikleri) ve unsquashfs. İlk AppImage'da yaklaşık 70 MB
// indirilir.
const std::vector<std::string> appImageLibraries = {
    "squashfs-tools",   "libgtk-3-0t64",   "libnss3",
    "libasound2t64",    "libgbm1",         "libcups2t64",
    "libsecret-1-0",    "libnotify4",      "libxss1",
    "libxtst6",         "libgl1",          "libegl1",
    "libopengl0",       "libgl1-mesa-dri", "libxkbcommon-x11-0",
    "libxcb-cursor0",   "libxcb-icccm4",   "libxcb-keysyms1",
    "libxcb-xinerama0", "libxcb-shape0",   "libxcb-xkb1",
    "libxcb-dri2-0",    "libsm6",          "libusb-1.0-0",
    "libgpg-error0",    "libgmp10",        "fonts-dejavu-core",
    "xdg-utils",        "dbus-x11"};

// Açılan AppImage'lar katmanın içinde buradadır: <paket>/icerik ve <paket>/bilgi (sürüm, KiB)
constexpr const char *appImageDirectory = "/opt/ankaros/";

// ankaros'ta systemd çalışmaz ama katmanda programları vardır. Bazı AppImage'lar (KeePassXC)
// systemd-run bulunca kendilerini onunla başlatır: karşılığı seçenekleri atlar, komutu çalıştırır.
constexpr const char *systemdRunShim = R"(#!/bin/sh
# ankaros: systemd yok, komut doğrudan çalıştırılır (docs/katmanlar.md)
while [ $# -gt 0 ]; do
  case "$1" in
    --) shift; break ;;
    -p | -u | -E | -M | -H | --unit | --slice | --property | --setenv | --description | --uid | --gid | --nice | --working-directory) shift 2 || exit 1 ;;
    -*) shift ;;
    *) break ;;
  esac
done
[ $# -gt 0 ] || exit 1
exec "$@"
)";

bool hasFreeSpace()
{
    constexpr uint64_t reserve = 512ull * 1024 * 1024;
    struct statvfs info = {};
    return statvfs(std::string(layersDirectory).c_str(), &info) != 0 ||
           uint64_t(info.f_bavail) * info.f_frsize > reserve;
}

uint16_t elfMachine()
{
#if defined(__aarch64__)
    return 183;
#else
    return 62;
#endif
}

// Açılmış AppImage'ın kaydı. .desktop dosyası olmayanlar dosya adıyla görünür.
std::vector<InstalledApp> readAppImageApp(const LayerInfo &layer, const std::string &package,
                                          const std::string &title, std::string &version)
{
    const std::string inside = appImageDirectory + package + "/icerik";
    const std::string root = layerRoot(layer.name) + inside;
    DesktopEntry entry;
    std::string id = title;
    entry.name = title;
    entry.application = true;
    // Kökteki dosya çoğunlukla usr/share/applications'taki aynı adlı dosyaya bağlantıdır. Bağlantı
    // izlenmez, adı kullanılır. Görünür ilk uygulama seçilir, yoksa ilk okunabilen.
    const std::string applications = "usr/share/applications";
    std::vector<std::string> candidates = listRootFiles(root, "", ".desktop");
    const std::vector<std::string> others = listRootFiles(root, applications, ".desktop");
    candidates.insert(candidates.end(), others.begin(), others.end());
    bool found = false;
    for (const std::string &file : candidates) {
        std::optional<std::string> text = readRootFile(root, file, maxDesktopSize);
        if (!text)
            text = readRootFile(root, applications + '/' + file, maxDesktopSize);
        if (!text)
            continue;
        const DesktopEntry current = parseDesktopEntry(*text);
        const bool visible = current.application && !current.hidden && !current.name.empty();
        if (found && !visible)
            continue;
        entry = current;
        id = file.substr(0, file.size() - std::strlen(".desktop"));
        found = true;
        if (visible)
            break;
    }
    version = cleanText(entry.version, 64);
    // Exec paketin içindeki programı adıyla verir, AppImage'ın girişi ise AppRun'dır
    entry.exec = appImageCommand(entry.exec, inside);
    InstalledApp app = makeInstalledApp(package, layer.name, id, entry);
    if (!app.name.empty()) {
        std::optional<IconFile> icon;
        if (entry.icon.find('/') == std::string::npos) {
            icon = readIcon(root, entry.icon);
            for (const char *extension : {".svg", ".png"}) {
                if (!icon)
                    icon = readIcon(root, '/' + entry.icon + extension);
            }
        }
        app.icon = storeIcon(layer, package, id, icon);
    }
    return {app};
}

// AppImage'ı katmanda açar. Dosya hiç çalıştırılmaz (kendi --appimage-extract'i de), içeriğini
// yetkisiz bir kullanıcı açar: unsquashfs'teki bir hata ya da setuid dosyalar root yetkisi vermez.
std::string installAppImage(const LayerInfo &layer, const std::string &target,
                            const std::string &path, Stages &stages)
{
    std::ifstream file(target, std::ios::binary);
    const ReadAt readAt = [&file](uint64_t offset, size_t size) {
        std::string data(size, '\0');
        file.clear();
        file.seekg(static_cast<std::streamoff>(offset));
        file.read(data.data(), static_cast<std::streamsize>(size));
        data.resize(static_cast<size_t>(std::max<std::streamsize>(file.gcount(), 0)));
        return data;
    };
    std::error_code sizeError;
    const uint64_t size = std::filesystem::file_size(target, sizeError);
    const AppImageInfo info = readAppImage(readAt, sizeError ? 0 : size, elfMachine());
    if (!info.error.empty())
        return info.error;
    const std::string package = appImagePackage(path);
    if (!validPackageName(package, PackageKind::Deb))
        return "Dosyanın adından uygulama adı çıkarılamadı, dosyayı yeniden adlandırın";

    stages.next("Hazırlanıyor", false);
    if (!repair(layer))
        return "Yarım kalan kurulum tamamlanamadı" + logHint;
    std::vector<std::string> check = {"dpkg", "-s"};
    std::vector<std::string> download = {"install", "--no-install-recommends", downloadOnly(layer)};
    std::vector<std::string> install = {"install", "--no-install-recommends"};
    for (std::vector<std::string> *command : {&check, &download, &install})
        command->insert(command->end(), appImageLibraries.begin(), appImageLibraries.end());
    // Kütüphaneler ilk AppImage'da kurulur, sonrakilerde internet gerekmez
    std::string ignored;
    const bool ready = runInLayer(layer, check, &ignored) == 0;
    stages.next("İndiriliyor", true);
    if (!ready) {
        refreshLists(layer);
        if (runManager(layer, download, stages) != 0)
            return "Gerekli kütüphaneler indirilemedi" + logHint;
    }
    stages.next("Kuruluyor", false);
    if (!ready && runManager(layer, install, stages) != 0)
        return "Gerekli kütüphaneler kurulamadı" + logHint;

    const std::string final = appImageDirectory + package;
    const std::string work = std::string(appImageDirectory) + ".yeni";
    const std::string content = work + "/icerik";
    if (runInLayer(layer, {"sh", "-c",
                           "rm -rf \"$1\" && mkdir -p \"$1/icerik\" && "
                           "chown nobody:nogroup \"$1/icerik\" && "
                           "printf %s \"$2\" > /usr/local/bin/systemd-run && "
                           "chmod 755 /usr/local/bin/systemd-run",
                           "sh", work, systemdRunShim}) != 0)
        return "AppImage açılamadı" + logHint;
    // Düşmanca bir squashfs küçük bir dosyadan yüzlerce GB açılabilir: aşama durdurulabilir ve
    // diskte hep boş yer bırakılır. Ayrı süreç ad alanı: açıcı bitince geride süreç kalamaz.
    stages.next("Açılıyor", true);
    bool full = false;
    const std::vector<std::string> extract = {"unshare",
                                              "--pid",
                                              "--fork",
                                              "--kill-child",
                                              "setpriv",
                                              "--reuid=nobody",
                                              "--regid=nogroup",
                                              "--clear-groups",
                                              "--no-new-privs",
                                              "unsquashfs",
                                              "-percentage",
                                              "-no-xattrs",
                                              "-f",
                                              "-d",
                                              content,
                                              "-o",
                                              std::to_string(info.offset),
                                              target};
    bool opened = runWatched(
                      inLayer(layer, extract),
                      [&](const std::string &line) {
                          const std::optional<int> percent = plainPercent(line);
                          if (percent)
                              stages.percent(*percent);
                          return percent.has_value();
                      },
                      [&] {
                          full = !hasFreeSpace();
                          return !full;
                      }) == 0;
    // Buradan sonrası yarıda kesilmez
    stages.next("Tamamlanıyor", false);
    // Dosyalar artık root'un: uygulamalar kendi programlarını değiştiremez. Eski sürüm ancak yenisi
    // hazır olunca silinir.
    opened = opened && runInLayer(layer, {"sh", "-c",
                                          "test -e \"$1/icerik/AppRun\" && "
                                          "chown -hR root:root \"$1/icerik\" && "
                                          "chmod -R u+rwX,go+rX,go-w,a-s \"$1/icerik\" && "
                                          "rm -rf \"$2\" && mv \"$1\" \"$2\"",
                                          "sh", work, final}) == 0;
    if (!opened) {
        runInLayer(layer, {"rm", "-rf", work});
        return full ? "Diskte yeterli yer yok" : "AppImage açılamadı" + logHint;
    }

    std::string version;
    const std::vector<InstalledApp> apps =
        readAppImageApp(layer, package, appImageTitle(path), version);
    std::string used;
    runInLayer(layer, {"du", "-sk", final}, &used);
    writeFile(layerRoot(layer.name) + final + "/bilgi",
              version + '\t' + used.substr(0, used.find_first_of("\t ")) + '\n');
    const std::vector<InstalledApp> known = loadRegistry();
    const std::string error = registerApps(layer, package, apps);
    // Kaydı olmayan dosyalar listede görünmez, kaldırılamazdı
    if (!error.empty() && std::none_of(known.begin(), known.end(), [&](const InstalledApp &app) {
            return app.package == package && app.layer == layer.name;
        }))
        runInLayer(layer, {"rm", "-rf", final});
    return error;
}

std::string install(const LayerInfo &layer, const std::string &path)
{
    const bool needsLayer = !layerInstalled(layer);
    // AppImage'ın iki aşaması fazla: açma ve tamamlama
    const int extra = packageKind(path) == PackageKind::AppImage ? 2 : 0;
    Stages stages((needsLayer ? 4 : 3) + extra);
    if (needsLayer && installLayer(layer, stages) != 0)
        return std::string(layer.title) + " katmanı kurulamadı" + logHint;
    const PackageKind kind = packageKind(path);
    const std::string name = kind == PackageKind::Deb   ? "paket.deb"
                             : kind == PackageKind::Rpm ? "paket.rpm"
                                                        : "paket.appimage";
    std::string directory;
    std::string error = copyToTemporary(path, name, directory);
    if (error.empty())
        error = kind == PackageKind::AppImage
                    ? installAppImage(layer, directory + '/' + name, path, stages)
                    : installCopied(layer, directory + '/' + name, stages);
    if (!directory.empty()) {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
    return error;
}

std::vector<StoreEntry> loadStore()
{
    return parseStore(readFile(storePath));
}

// Debian deposundan bir uygulamayı paketleriyle kurar. Katalogdakiler yalnızca gerekenlerle kurulur
// (önerilen paketler diskte iki kat yer kaplardı), kullanıcının adıyla seçtiği paket önerileriyle.
std::string installFromStore(const LayerInfo &layer, const std::string &name,
                             const StoreEntry *entry, Stages &stages)
{
    const std::vector<std::string> packages =
        entry ? entry->packages : std::vector<std::string>{name};
    std::vector<std::string> download = {"install", downloadOnly(layer)};
    std::vector<std::string> install = {"install"};
    for (std::vector<std::string> *command : {&download, &install}) {
        if (entry)
            command->push_back("--no-install-recommends");
        command->insert(command->end(), packages.begin(), packages.end());
    }
    stages.next("İndiriliyor", true);
    std::string known;
    if (runInLayer(layer, {"apt-cache", "show", "--no-all-versions", packages.front()}, &known) !=
            0 ||
        known.empty())
        return "Debian deposunda bulunamadı";
    if (runManager(layer, download, stages) != 0)
        return "İndirilemedi" + logHint;
    stages.next("Kuruluyor", false);
    if (runManager(layer, install, stages) != 0)
        return "Kurulamadı" + logHint;
    std::vector<InstalledApp> apps = readPackageApps(layer, packages);
    // Uygulama mağazada göründüğü adla açılsın ("Firefox ESR" değil "Firefox")
    if (entry && !apps.front().command.empty())
        apps.front().name = entry->name;
    return registerApps(layer, packages.front(), std::move(apps));
}

// Seçilen uygulamaları sırayla kurar. Biri kurulamazsa diğerleri yine kurulur.
std::string installSelected(const LayerInfo &layer, const std::vector<std::string> &names)
{
    const std::vector<StoreEntry> store = loadStore();
    const bool needsLayer = !layerInstalled(layer);
    std::string failed;
    std::string reason;
    for (size_t i = 0; i < names.size(); ++i) {
        std::string remaining;
        for (size_t j = i + 1; j < names.size(); ++j)
            remaining += (remaining.empty() ? "" : ",") + names[j];
        report("sira\t" + names[i] + '\t' + remaining);
        // İlk uygulamadan önce katman ve paket listesi hazırlanır
        Stages stages(i > 0 ? 2 : needsLayer ? 4 : 3);
        if (i == 0) {
            if (needsLayer && installLayer(layer, stages) != 0)
                return std::string(layer.title) + " katmanı kurulamadı" + logHint;
            stages.next("Hazırlanıyor", false);
            if (!repair(layer))
                return "Yarım kalan kurulum tamamlanamadı" + logHint;
            stages.relabel("Hazırlanıyor", true);
            refreshLists(layer);
        }
        const StoreEntry *entry = findStoreEntry(store, names[i]);
        const std::string error = installFromStore(layer, names[i], entry, stages);
        if (error.empty()) {
            report("kuruldu");
            continue;
        }
        failed += (failed.empty() ? "" : ", ") + (entry ? entry->name : names[i]);
        reason = error;
    }
    if (failed.empty())
        return {};
    return names.size() == 1 ? reason : "Kurulamayanlar: " + failed + logHint;
}

// Koşula uyan kayıtları listeden ve simgelerini diskten siler
std::string forget(const std::function<bool(const InstalledApp &)> &matches)
{
    std::vector<InstalledApp> apps = loadRegistry();
    const std::vector<InstalledApp> before = apps;
    std::erase_if(apps, matches);
    if (!saveRegistry(apps))
        return "Uygulama listesi yazılamadı";
    removeUnusedIcons(before, apps);
    return {};
}

std::string remove(const LayerInfo &layer, const std::string &package)
{
    Stages stages(1);
    stages.next("Kaldırılıyor", false);
    // dnf artık gerekmeyen bağımlılıkları kendisi de kaldırır
    std::vector<std::string> arguments = {"remove", package};
    if (usesApt(layer)) {
        arguments = {"purge", "--autoremove", package};
        // Mağazadan kurulan uygulamanın diğer paketleri (dili, yazı tipleri) artık isteğe bağlı
        // sayılır: --autoremove başka bir uygulamanın kullanmadıklarını da kaldırır
        const std::vector<StoreEntry> store = loadStore();
        const StoreEntry *entry = findStoreEntry(store, package);
        if (entry && entry->packages.size() > 1) {
            std::vector<std::string> mark = {"apt-mark", "auto"};
            mark.insert(mark.end(), entry->packages.begin() + 1, entry->packages.end());
            runInLayer(layer, mark);
        }
    }
    const bool removed = isAppImagePackage(package)
                             ? runInLayer(layer, {"rm", "-rf", appImageDirectory + package}) == 0
                             : runManager(layer, arguments, stages) == 0;
    if (!removed)
        return "Paket kaldırılamadı" + logHint;
    const std::string error = forget(
        [&](const InstalledApp &app) { return app.package == package && app.layer == layer.name; });
    saveLayerSize(layer);
    return error;
}

std::string addLayer(const LayerInfo &layer)
{
    Stages stages(1);
    if (installLayer(layer, stages) != 0)
        return std::string(layer.title) + " katmanı kurulamadı" + logHint;
    saveLayerSize(layer);
    return {};
}

std::string removeLayer(const LayerInfo &layer)
{
    Stages stages(1);
    stages.next("Siliniyor", false);
    if (run({"ank", "katman", "sil", layer.name}) != 0)
        return "Katman silinemedi" + logHint;
    return forget([&](const InstalledApp &app) { return app.layer == layer.name; });
}

std::string updateLayer(const LayerInfo &layer)
{
    Stages stages(3);
    stages.next("Hazırlanıyor", false);
    if (!repair(layer))
        return "Yarım kalan kurulum tamamlanamadı" + logHint;
    // Eskiden kurulmuş katmanlara sonradan eklenen ayarlar. Olmazsa güncelleme yine de sürer.
    run({"ank", "katman", "hazirla", layer.name});
    stages.next("İndiriliyor", true);
    if (!refreshLists(layer) || runManager(layer, {"upgrade", downloadOnly(layer)}, stages) != 0)
        return "Güncellemeler indirilemedi" + logHint;
    stages.next("Güncelleniyor", false);
    if (runManager(layer, {"upgrade"}, stages) != 0)
        return "Katman güncellenemedi" + logHint;
    saveLayerSize(layer);
    return {};
}

// Root şifre vermez. Diğer kullanıcılar kendi şifrelerini verir, giriş ekranındakiyle aynı denetim.
std::string authorize(uid_t uid, const std::string &password)
{
    if (uid == 0)
        return {};
    const passwd *account = getpwuid(uid);
    if (!account || account->pw_uid < 1000)
        return "Bu kullanıcı paket kuramaz";
    if (!checkPassword(account->pw_name, password)) {
        // Şifre denemelerini yavaşlatır, servis tek istek işlediği için diğerleri de bekler
        sleep(2);
        return "Şifre yanlış";
    }
    return {};
}

// Süren iş: alt sürecin ilerlemesi buraya okunur
struct Job
{
    pid_t pid = -1;
    int fd = -1;
    uid_t uid = 0;
    std::string kind; // kur, depo-kur, kaldir, katman-kur, katman-sil, katman-guncelle
    std::string name;
    std::string layer;
    std::string buffer;
    std::string stage; // "etiket yüzde adım toplam durdurulabilir", sekmeyle
    std::string temporary;
    std::string remaining; // depo-kur: sırada bekleyenler, virgülle
    bool stoppable = false;
    bool stopped = false;
    ControlServer::Reply reply;

    bool running() const { return pid > 0; }
};

ControlServer control;
int epollFd = -1;
Job job;
std::vector<std::string> installedLines;

std::string firstLine(const std::string &text)
{
    return text.substr(0, text.find_first_of("\r\n\t"));
}

std::string firstRow(const std::string &text)
{
    return text.substr(0, text.find_first_of("\r\n"));
}

// Bir katmanın ve paketlerinin satırları. Sürüm ve boyut katmanın paket yöneticisinden gelir.
void appendLayer(const LayerInfo &layer, const std::vector<InstalledApp> &apps)
{
    // Bir paketin birden çok uygulaması olabilir, listede paket bir kez görünür
    std::vector<std::pair<std::string, std::string>> packages;
    for (const InstalledApp &app : apps) {
        if (app.layer != layer.name)
            continue;
        const auto known = std::find_if(packages.begin(), packages.end(), [&](const auto &entry) {
            return entry.first == app.package;
        });
        if (known == packages.end())
            packages.emplace_back(app.package, app.name);
        else if (known->second.empty())
            known->second = app.name;
    }
    const bool installed = layerInstalled(layer);
    installedLines.push_back(
        std::string("katman\t") + layer.name + '\t' + layer.title + '\t' + (installed ? "1" : "0") +
        '\t' + std::to_string(packages.size()) + '\t' +
        (installed ? firstLine(readFile(layerDirectory(layer) + "/boyut")) : std::string()));
    if (packages.empty() || !installed)
        return;

    const bool deb = usesApt(layer);
    std::vector<std::string> query = {"rpm", "-q", "--qf",
                                      "%{NAME}\\t%{VERSION}-%{RELEASE}\\t%{LONGSIZE}\\n"};
    if (deb)
        query = {"dpkg-query", "-W", "-f", "${Package}\\t${Version}\\t${Installed-Size}\\n"};
    std::string output;
    const size_t fixed = query.size();
    for (const auto &entry : packages) {
        if (!isAppImagePackage(entry.first))
            query.push_back(entry.first);
        else
            output += entry.first + '\t' +
                      firstRow(readRootFile(layerRoot(layer.name),
                                            appImageDirectory + entry.first + "/bilgi", 4096)
                                   .value_or("\t")) +
                      '\n';
    }
    if (query.size() > fixed)
        runInLayer(layer, query, &output);
    for (const auto &[package, name] : packages) {
        std::string version;
        std::string size;
        std::stringstream lines(output);
        for (std::string line; std::getline(lines, line);) {
            if (!line.starts_with(package + '\t'))
                continue;
            const size_t tab = line.rfind('\t');
            version = line.substr(package.size() + 1,
                                  tab > package.size() ? tab - package.size() - 1 : 0);
            size = line.substr(tab + 1);
            // rpm bayt verir, dpkg KiB
            if (!deb)
                size = std::to_string(strtoull(size.c_str(), nullptr, 10) / 1024);
        }
        installedLines.push_back("uygulama\t" + package + '\t' + (name.empty() ? package : name) +
                                 '\t' + layer.title + '\t' + version + '\t' + size + '\t' +
                                 (name.empty() ? "0" : "1") + '\t' + layer.name);
    }
}

// Kurulu katmanlar ve paketler (docs/katmanlar.md, "izle")
void refreshInstalled()
{
    installedLines.clear();
    const std::vector<InstalledApp> apps = loadRegistry();
    for (const LayerInfo &layer : layers)
        appendLayer(layer, apps);
}

std::vector<std::string> stateLines()
{
    std::vector<std::string> lines = installedLines;
    if (job.running() && !job.stage.empty())
        lines.push_back("is\t" + job.kind + '\t' + job.name + '\t' + job.stage + '\t' +
                        job.remaining);
    return lines;
}

// İşi alt süreçte başlatır. İstemci iş bitince cevap alır.
ControlServer::Reply startJob(const std::string &kind, const std::string &name,
                              const LayerInfo &layer, uid_t uid,
                              const std::function<std::string()> &work)
{
    ControlServer::Reply reply;
    int pipeFds[2] = {-1, -1};
    if (pipe2(pipeFds, O_CLOEXEC) != 0) {
        reply.error = "İş başlatılamadı";
        return reply;
    }
    const pid_t pid = fork();
    if (pid == 0) {
        // Kendi süreç grubu: durdurulunca çalıştırdığı programlar da durur
        setpgid(0, 0);
        close(pipeFds[0]);
        reportFd = pipeFds[1];
        const std::string error = work();
        if (!error.empty())
            report("hata\t" + error);
        report("bitti");
        _exit(0);
    }
    close(pipeFds[1]);
    if (pid < 0) {
        close(pipeFds[0]);
        reply.error = "İş başlatılamadı";
        return reply;
    }
    setpgid(pid, pid);
    fcntl(pipeFds[0], F_SETFL, O_NONBLOCK);
    job = Job();
    job.pid = pid;
    job.fd = pipeFds[0];
    job.uid = uid;
    job.kind = kind;
    job.name = name;
    job.layer = layer.name;
    // "bitti" satırı gelmezse alt süreç yarıda ölmüştür
    job.reply.error = "İşlem yarıda kesildi" + logHint;
    epoll_event event{};
    event.events = EPOLLIN;
    event.data.fd = job.fd;
    epoll_ctl(epollFd, EPOLL_CTL_ADD, job.fd, &event);
    // Alt süreç ilk aşamayı bildirmeden: izleyen, şifrenin kabul edildiğini hemen görsün
    job.stage = "Hazırlanıyor\t-1\t0\t0\t0";
    control.broadcast(stateLines());
    reply.deferred = true;
    return reply;
}

void finishJob()
{
    epoll_ctl(epollFd, EPOLL_CTL_DEL, job.fd, nullptr);
    close(job.fd);
    // Ad alanının ilk süreci SIGTERM'i yok sayar, durdurulan açıcı bir süre daha yazabilirdi.
    // Temizlikten önce grupta kimse kalmamalı.
    kill(-job.pid, SIGKILL);
    waitFor(job.pid);
    for (int i = 0; i < 100 && kill(-job.pid, 0) == 0; ++i)
        usleep(20'000);
    // Yarıda ölen sürecin bıraktıkları
    std::error_code ignored;
    if (!job.temporary.empty())
        std::filesystem::remove_all(job.temporary, ignored);
    std::filesystem::remove_all(std::filesystem::path(layersDirectory) / (".indirme-" + job.layer),
                                ignored);
    std::filesystem::remove_all(layerRoot(job.layer) + appImageDirectory + ".yeni", ignored);
    ControlServer::Reply reply = job.reply;
    if (job.stopped && !reply.error.empty())
        reply.error = "Durduruldu";
    job = Job();
    refreshInstalled();
    control.broadcast(stateLines());
    control.complete(reply);
}

void readJob()
{
    char buffer[4096];
    ssize_t n;
    while ((n = read(job.fd, buffer, sizeof buffer)) > 0)
        job.buffer.append(buffer, static_cast<size_t>(n));
    const bool ended = n == 0 || (errno != EAGAIN && errno != EINTR);

    bool changed = false;
    std::string error;
    size_t end;
    while ((end = job.buffer.find('\n')) != std::string::npos) {
        const std::string line = job.buffer.substr(0, end);
        job.buffer.erase(0, end + 1);
        const size_t tab = line.find('\t');
        const std::string type = line.substr(0, tab);
        const std::string value = tab == std::string::npos ? "" : line.substr(tab + 1);
        if (type == "asama") {
            job.stage = value;
            job.stoppable = value.ends_with("\t1");
            changed = true;
        } else if (type == "satir") {
            job.reply.lines.push_back(value);
        } else if (type == "sira") {
            const size_t split = value.find('\t');
            job.name = value.substr(0, split);
            job.remaining = split == std::string::npos ? "" : value.substr(split + 1);
        } else if (type == "kuruldu") {
            // Sıradakiler beklerken kurulan uygulama listede hemen görünsün
            refreshInstalled();
            changed = true;
        } else if (type == "gecici") {
            job.temporary = value;
        } else if (type == "hata") {
            job.reply.error = value;
            job.reply.lines.clear();
            error = value;
        } else if (type == "bitti" && error.empty()) {
            job.reply.error.clear();
        }
    }
    if (ended)
        finishJob();
    else if (changed)
        control.broadcast(stateLines());
}

ControlServer::Reply stopJob(uid_t uid)
{
    ControlServer::Reply reply;
    if (!job.running()) {
        reply.error = "Süren bir işlem yok";
    } else if (uid != 0 && uid != job.uid) {
        reply.error = "Bu işlemi başka bir kullanıcı başlattı";
    } else if (!job.stoppable) {
        reply.error = "Bu aşama durdurulamaz";
    } else {
        job.stopped = true;
        kill(-job.pid, SIGTERM);
    }
    return reply;
}

// Kaldırılacak paketin katmanı. target: "paket" ya da "katman/paket", sonunda yalnızca paket adı
// kalır. Bulunamazsa ya da belirsizse nullptr döner ve error dolar.
const LayerInfo *findInstalled(std::string &target, std::string &error)
{
    const size_t slash = target.find('/');
    const std::string wanted = slash == std::string::npos ? "" : target.substr(0, slash);
    const std::string package = slash == std::string::npos ? target : target.substr(slash + 1);
    const LayerInfo *found = nullptr;
    for (const InstalledApp &app : loadRegistry()) {
        const LayerInfo *layer = layerNamed(app.layer);
        if (!layer || app.package != package || !validPackageName(package, layer->kind) ||
            (!wanted.empty() && wanted != app.layer))
            continue;
        if (found && found != layer) {
            error = "Paket iki katmanda da kurulu, katmanı da yazın: " + app.layer + '/' + package;
            return nullptr;
        }
        found = layer;
    }
    if (!found)
        error = "Bu paket ank ile kurulmamış: " + target;
    else
        target = package;
    return found;
}

// Şifre isteyen komutlar. target: paket dosyası, paket adı, depodan kurulacaklar (virgülle) ya da
// katman adı
ControlServer::Reply handleJobCommand(const std::string &name, std::string target,
                                      const std::string &password, uid_t uid)
{
    ControlServer::Reply reply;
    if (job.running())
        reply.error = "Başka bir işlem sürüyor, bitmesini bekleyin";
    else
        reply.error = authorize(uid, password);
    if (!reply.error.empty())
        return reply;

    if (name == "kur") {
        reply.error = packageProblem(target);
        if (!reply.error.empty())
            return reply;
        const LayerInfo &layer = *layerFor(packageKind(target));
        const bool appImage = packageKind(target) == PackageKind::AppImage;
        return startJob(name,
                        appImage ? cleanText(appImageTitle(target)) : shortPackageName(target),
                        layer, uid, [&] { return install(layer, target); });
    }
    if (name == "depo-kur") {
        const std::vector<std::string> names = parseStoreRequest(target);
        if (names.empty()) {
            reply.error = "Geçerli bir paket adı değil: " + target;
            return reply;
        }
        const LayerInfo &layer = *layerFor(PackageKind::Deb);
        return startJob(name, names.front(), layer, uid,
                        [&] { return installSelected(layer, names); });
    }
    if (name == "kaldir") {
        const std::vector<StoreEntry> store = loadStore();
        if (const StoreEntry *entry = findStoreEntry(store, target))
            target = entry->packages.front();
        const LayerInfo *layer = findInstalled(target, reply.error);
        if (!layer)
            return reply;
        return startJob(name, std::string(layer->name) + '/' + target, *layer, uid,
                        [&] { return remove(*layer, target); });
    }
    const LayerInfo *layer = layerNamed(target);
    if (!layer)
        reply.error = "Bilinmeyen katman: " + target;
    else if ((name == "katman-kur") == layerInstalled(*layer))
        reply.error = name == "katman-kur" ? "Katman zaten kurulu" : "Katman kurulu değil";
    if (!reply.error.empty())
        return reply;
    return startJob(name, target, *layer, uid, [&] {
        return name == "katman-kur"   ? addLayer(*layer)
               : name == "katman-sil" ? removeLayer(*layer)
                                      : updateLayer(*layer);
    });
}

ControlServer::Reply handleCommand(const std::vector<std::string> &command, uid_t uid)
{
    ControlServer::Reply reply;
    const std::string &name = command[0];
    if (name == "liste") {
        for (const InstalledApp &app : loadRegistry())
            reply.lines.push_back(app.package + '\t' + app.name + '\t' + app.layer);
    } else if (name == "izle") {
        // Katman ank ile elle de kurulup silinebilir, her yeni izleyicide yeniden okunur
        refreshInstalled();
        reply.lines = stateLines();
        reply.subscribe = true;
    } else if (name == "durdur") {
        reply = stopJob(uid);
    } else if ((name == "kur" || name == "depo-kur" || name == "kaldir" || name == "katman-kur" ||
                name == "katman-sil" || name == "katman-guncelle") &&
               command.size() >= 2) {
        reply = handleJobCommand(name, command[1], command.size() > 2 ? command[2] : "", uid);
    } else {
        reply.error = "bilinmeyen komut: " + name;
    }
    return reply;
}

} // namespace

int main()
{
    if (getuid() != 0) {
        fprintf(stderr, "ankaros-apps root olarak çalışmalıdır\n");
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    epollFd = epoll_create1(EPOLL_CLOEXEC);
    mkdir("/run/ankaros", 0755);
    if (!control.listen(appsSocketPath, epollFd, handleCommand)) {
        fprintf(stderr, "soket açılamadı: %s: %s\n", appsSocketPath, strerror(errno));
        return 1;
    }

    for (;;) {
        epoll_event events[16];
        const int count = epoll_wait(epollFd, events, 16, -1);
        for (int i = 0; i < count; ++i) {
            if (job.running() && events[i].data.fd == job.fd)
                readJob();
            else
                control.handle(events[i].data.fd);
        }
    }
}
