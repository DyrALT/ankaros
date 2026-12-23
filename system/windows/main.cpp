// ankaros-windows: Windows programlarını Windows katmanında (Wine) açar (docs/windows.md, karar
// 0021).
//
//   ankaros-windows DOSYA [ARGÜMAN...]   .exe, .msi, .lnk ya da .bat dosyasını açar
//   ankaros-windows --kisayol KIMLIK     listedeki programı açar (başlat paneli bunu kullanır)
//   ankaros-windows --kaldir             Wine'ın program kaldırma penceresini açar
//   ankaros-windows --tara               uygulama listesini yeniler
//
// Kullanıcının yetkisiyle çalışır, root olarak açılmaz: bir Windows kurulum programı sisteme
// dokunamaz. Programlar kullanıcının kendi klasörüne kurulur. Kurulum sürerken Wine'ın yazdığı
// kısayollar izlenir, yenileri uygulama listesine (uygulamalar.json) eklenir, AppCatalog onu okur.
#include "appicon.h"
#include "appstore.h"
#include "layer.h"
#include "windowsapp.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

using namespace ankaros;
namespace fs = std::filesystem;

namespace {

constexpr useconds_t scanInterval = 2'000'000;
constexpr size_t maxDesktopSize = 64 * 1024;

// Kullanıcının Windows programlarının yeri: veri diskinde <kullanıcı no>, yalnızca sahibine açık.
// Ev klasörü kök dosya sistemindedir (karar 0017), Wine'ın gigabaytlarca dosyası oraya sığmaz.
constexpr const char *windowsDirectory = "/var/lib/ankaros/windows";
// Aynı yer katmanın içinden (ankaros::sharedPaths)
constexpr const char *insideDirectory = "/run/ankaros/windows";

struct Folders
{
    std::string base;
    std::string prefix;       // Wine'ın C: sürücüsü ve ayarları
    std::string applications; // Wine'ın yazdığı kısayollar (.desktop)
    std::string icons;        // başlat panelinin okuduğu simgeler
    std::string catalog;
};

Folders folders()
{
    Folders f;
    f.base = std::string(windowsDirectory) + '/' + std::to_string(getuid());
    f.prefix = f.base + "/onek";
    // readIcon simgeyi bir kök dosya sisteminde (usr/share/icons) arar, Wine'a öyle yazdırılır
    f.applications = f.base + "/usr/share/applications";
    f.icons = f.base + "/simgeler";
    f.catalog = f.base + "/uygulamalar.json";
    return f;
}

// Üst klasöre herkes yazabilir (/tmp gibi): kullanıcının klasörünü başkası açmış olmamalı
bool ownFolder(const std::string &path)
{
    struct stat info = {};
    return (mkdir(path.c_str(), 0700) == 0 || errno == EEXIST) && lstat(path.c_str(), &info) == 0 &&
           S_ISDIR(info.st_mode) && info.st_uid == getuid() && (info.st_mode & 0077) == 0;
}

std::string readFile(const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// İçerik değiştiyse yazar. Geçici dosyayla: okuyan yarım dosya görmesin.
bool writeIfChanged(const std::string &path, const std::string &text)
{
    if (access(path.c_str(), F_OK) == 0 && readFile(path) == text)
        return true;
    const std::string temporary = path + ".yeni";
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file << text;
    file.close();
    return file.good() && rename(temporary.c_str(), path.c_str()) == 0;
}

// Wine'ın yazdığı kısayollardan uygulama listesini yeniden oluşturur
void scan(const Folders &f)
{
    // Aynı anda açık iki program birbirinin geçici dosyasını bozmasın
    const int lock = open((f.base + "/kilit").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (lock >= 0)
        flock(lock, LOCK_EX);
    std::vector<InstalledApp> apps;
    const std::string suffix = ".desktop";
    std::error_code error;
    for (auto it = fs::recursive_directory_iterator(f.applications + "/wine", error);
         !error && it != fs::recursive_directory_iterator(); it.increment(error)) {
        const std::string path = it->path().string();
        if (!path.ends_with(suffix) || !it->is_regular_file(error) ||
            it->file_size(error) > maxDesktopSize)
            continue;
        const std::string id = path.substr(f.applications.size() + 1,
                                           path.size() - f.applications.size() - 1 - suffix.size());
        const DesktopEntry entry = parseDesktopEntry(readFile(path));
        InstalledApp app = makeWindowsApp(id, entry);
        if (app.name.empty() || std::any_of(apps.begin(), apps.end(), [&](const InstalledApp &a) {
                return a.name == app.name;
            }))
            continue;
        if (const auto icon = readIcon(f.base, entry.icon)) {
            const std::string file = f.icons + '/' + iconFileName("windows", id, icon->extension);
            if (writeIfChanged(file, icon->data))
                app.icon = file;
        }
        apps.push_back(std::move(app));
    }
    // Klasör sırası rastgeledir, liste her taramada aynı çıksın
    std::sort(apps.begin(), apps.end(),
              [](const InstalledApp &a, const InstalledApp &b) { return a.name < b.name; });
    if (!writeIfChanged(f.catalog, formatCatalog(apps)))
        fprintf(stderr, "ankaros-windows: uygulama listesi yazılamadı: %s\n", strerror(errno));
    // Kaldırılan programların simgeleri
    for (const auto &entry : fs::directory_iterator(f.icons, error)) {
        const std::string path = entry.path().string();
        if (std::none_of(apps.begin(), apps.end(),
                         [&](const InstalledApp &app) { return app.icon == path; }))
            unlink(path.c_str());
    }
    if (lock >= 0)
        close(lock);
}

// Komutu Windows katmanında başlatır (quiet: çıktısı gösterilmez)
pid_t start(const std::vector<std::string> &command, bool quiet = false)
{
    const pid_t pid = fork();
    if (pid != 0)
        return pid;
    if (quiet) {
        const int null = open("/dev/null", O_RDWR | O_CLOEXEC);
        dup2(null, STDOUT_FILENO);
        dup2(null, STDERR_FILENO);
    }
    std::vector<std::string> arguments = {"ankaros-katman", "windows", "--"};
    arguments.insert(arguments.end(), command.begin(), command.end());
    std::vector<char *> argv;
    for (std::string &argument : arguments)
        argv.push_back(argument.data());
    argv.push_back(nullptr);
    execvp(argv[0], argv.data());
    fprintf(stderr, "ankaros-windows: ankaros-katman: %s\n", strerror(errno));
    _exit(127);
}

// Süreç bitene kadar bekler, o sırada listeyi yeniler
int watch(pid_t pid, const Folders &f)
{
    int status = 0;
    for (;;) {
        const pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == pid || (done < 0 && errno != EINTR))
            break;
        usleep(scanInterval);
        scan(f);
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

// Wine ekranın ölçeğini X11'den öğrenmez, kendi DPI ayarını okur. Bildirilmezse Retina ekranda
// (ölçek 2) programlar yarı boyutta çizilir. Ayar ölçek değişince bir kez yazılır, kullanıcının
// sonradan winecfg'de seçtiği DPI ezilmez.
void applyScale(const Folders &f)
{
    const char *value = getenv("ANKAROS_OLCEK"); // ankaros-session verir
    const std::string scale = value ? value : "";
    if (scale != "1" && scale != "2")
        return;
    const std::string marker = f.prefix + "/.ankaros-olcek";
    const std::string applied = readFile(marker);
    if (scale == (applied.empty() ? "1" : applied))
        return;
    int status = 0;
    const pid_t reg =
        start({"wine", "reg", "add", "HKCU\\Control Panel\\Desktop", "/v", "LogPixels", "/t",
               "REG_DWORD", "/d", scale == "2" ? "192" : "96", "/f"},
              true);
    if (reg < 0 || waitpid(reg, &status, 0) != reg || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        fputs("ankaros-windows: ekran ölçeği Wine'a bildirilemedi\n", stderr);
        return;
    }
    writeIfChanged(marker, scale);
    // Yeni DPI, Wine'ın masaüstü süreci yeniden başlayınca geçerli olur. Başka bir Windows programı
    // açıksa Wine kapanmaz, sonsuza kadar beklenmez.
    const pid_t server = start({"wineserver", "-w"}, true);
    for (int i = 0; server > 0 && waitpid(server, &status, WNOHANG) == 0; ++i) {
        if (i == 100) {
            kill(server, SIGTERM);
            waitpid(server, &status, 0);
            break;
        }
        usleep(100'000);
    }
}

int usage()
{
    fputs("Kullanım: ankaros-windows DOSYA [ARGÜMAN...] | --kisayol KIMLIK | --kaldir | --tara\n",
          stderr);
    return 2;
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 2)
        return usage();
    if (getuid() == 0) {
        fputs("ankaros-windows: Windows programları root olarak açılmaz\n", stderr);
        return 1;
    }
    if (access((layerRoot("windows") + "/usr/bin/wine").c_str(), X_OK) != 0) {
        fputs("ankaros-windows: Windows katmanı kurulu değil (Paket Merkezi › Katmanlar)\n",
              stderr);
        return 1;
    }
    const Folders f = folders();
    if (!ownFolder(f.base)) {
        fprintf(stderr, "ankaros-windows: %s kullanılamıyor\n", f.base.c_str());
        return 1;
    }
    std::error_code error;
    for (const std::string &directory : {f.prefix, f.applications, f.icons})
        fs::create_directories(directory, error);
    if (error) {
        fprintf(stderr, "ankaros-windows: klasör açılamadı: %s\n", error.message().c_str());
        return 1;
    }

    const std::string first = argv[1];
    std::vector<std::string> command;
    if (first == "--tara" && argc == 2) {
        scan(f);
        return 0;
    }
    if (first == "--kaldir" && argc == 2) {
        command = {"wine", "uninstaller"};
    } else if (first == "--kisayol" && argc == 3) {
        const std::string path = f.applications + '/' + argv[2] + ".desktop";
        if (validShortcutId(argv[2]))
            command = desktopArguments(parseDesktopEntry(readFile(path)).exec);
        if (command.empty()) {
            fprintf(stderr, "ankaros-windows: kısayol bulunamadı: %s\n", argv[2]);
            scan(f);
            return 1;
        }
    } else if (first.starts_with("--")) {
        return usage();
    } else {
        char resolved[PATH_MAX];
        if (!realpath(argv[1], resolved) || !isWindowsFile(resolved)) {
            fprintf(stderr, "ankaros-windows: Windows programı bulunamadı: %s\n", argv[1]);
            return 1;
        }
        const std::string path = resolved;
        // Kullanıcının C: sürücüsü katmanın içinde başka bir yoldadır
        std::string inner = path;
        if (inner.starts_with(f.base + '/'))
            inner = std::string(insideDirectory) + '/' + std::to_string(getuid()) +
                    inner.substr(f.base.size());
        command = {"wine", "start", "/wait", "/unix", inner};
        command.insert(command.end(), argv + 2, argv + argc);
        // Programlar yanlarındaki dosyaları çalışma klasöründe arar
        setenv("ANKAROS_KATMAN_KLASOR", fs::path(inner).parent_path().c_str(), 1);
    }

    const std::string inside = std::string(insideDirectory) + '/' + std::to_string(getuid());
    setenv("WINEPREFIX", (inside + "/onek").c_str(), 1);
    setenv("XDG_DATA_HOME", (inside + "/usr/share").c_str(), 1);
    // Wine bir masaüstü görmezse kısayolları yazmaz, program başlat paneline düşmezdi
    setenv("XDG_CURRENT_DESKTOP", "ankaros", 0);
    // Mono (.NET) ve Gecko (HTML) indirme sorusu her yeni kurulumda ayrı pencere açardı
    setenv("WINEDLLOVERRIDES", "mscoree,mshtml=", 0);
    setenv("WINEDEBUG", "-all", 0);

    applyScale(f);
    const int code = watch(start(command), f);
    // Kurulum programı kapandıktan sonra da süren işler (kısayolları yazan winemenubuilder)
    watch(start({"wineserver", "-w"}), f);
    scan(f);
    return code;
}
