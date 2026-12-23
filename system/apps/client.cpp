// ank-paket: ank kur, kaldir ve liste komutlarını ankaros-apps servisine iletir. Şifreyi
// terminalden okur, ank kabuk betiği olduğu için Unix soketine kendisi bağlanamaz.
#include "appstore.h"
#include "protocol.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <string>
#include <strings.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

using namespace ankaros;

namespace {

// Terminalde yazılanı göstermeden bir satır okur
std::string readPassword()
{
    const int fd = open("/dev/tty", O_RDWR | O_CLOEXEC);
    const int input = fd >= 0 ? fd : STDIN_FILENO;
    termios saved = {};
    const bool isTerminal = tcgetattr(input, &saved) == 0;
    if (isTerminal) {
        termios silent = saved;
        silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(input, TCSAFLUSH, &silent);
    }
    fputs("Şifre: ", stderr);
    fflush(stderr);
    std::string password;
    char c;
    while (read(input, &c, 1) == 1 && c != '\n')
        password += c;
    if (isTerminal) {
        tcsetattr(input, TCSAFLUSH, &saved);
        fputs("\n", stderr);
    }
    if (fd >= 0)
        close(fd);
    return password;
}

// "is" satırından terminalde gösterilecek metin: "(2/3) İndiriliyor %40". İş satırı değilse boş.
std::string progressText(const std::string &line)
{
    std::vector<std::string> fields;
    for (size_t start = 0; start <= line.size();) {
        const size_t tab = std::min(line.find('\t', start), line.size());
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    // is, komut, ad, aşama, yüzde, adım, toplam, durdurulabilir
    if (fields.size() < 8 || fields[0] != "is")
        return {};
    std::string text = fields[3];
    if (fields[6] != "0")
        text = '(' + fields[5] + '/' + fields[6] + ") " + text;
    if (!fields[4].starts_with('-'))
        text += " %" + fields[4];
    return text;
}

// Servisin durum yayınını ("izle") okuyup ilerlemeyi tek satırda yeniler. İş sürerken ayrı bir
// süreçte çalışır, iş bitince öldürülür.
void showProgress()
{
    const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    strncpy(address.sun_path, appsSocketPath, sizeof address.sun_path - 1);
    if (fd < 0 || connect(fd, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0 ||
        send(fd, "izle\n", 5, MSG_NOSIGNAL) != 5)
        return;
    std::string pending;
    std::string shown;
    char buffer[4096];
    ssize_t n;
    while ((n = read(fd, buffer, sizeof buffer)) > 0) {
        pending.append(buffer, static_cast<size_t>(n));
        size_t end;
        while ((end = pending.find('\n')) != std::string::npos) {
            const std::string text = progressText(pending.substr(0, end));
            pending.erase(0, end + 1);
            if (text.empty() || text == shown)
                continue;
            shown = text;
            fprintf(stderr, "\r\033[K%s", text.c_str());
            fflush(stderr);
        }
    }
}

int openWindowsFile(const std::string &path)
{
    puts("Program açılıyor. Başlat menüsüne eklediği uygulamalar başlat panelinde görünür.");
    fflush(stdout);
    execlp("ankaros-windows", "ankaros-windows", path.c_str(), nullptr);
    perror("ank: ankaros-windows");
    return 1;
}

int usage()
{
    fputs("Kullanım: ank kur DOSYA ya da AD | ank kaldir PAKET | ank liste\n", stderr);
    return 2;
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 2)
        return usage();
    const std::string name = argv[1];
    std::vector<std::string> command = {name};
    std::string windowsFile;
    if (name == "kur" || name == "kaldir") {
        if (argc != 3)
            return usage();
        std::string target = argv[2];
        if (name == "kur") {
            char resolved[PATH_MAX];
            // Yolu ya da paket uzantısı olmayan ad depodan kurulur: ank kur firefox
            const bool path = target.find('/') != std::string::npos ||
                              packageKind(target) != PackageKind::Unknown;
            if (!path) {
                command[0] = "depo-kur";
            } else if (!realpath(argv[2], resolved)) {
                fprintf(stderr, "ank: dosya bulunamadı: %s\n", argv[2]);
                return 1;
            } else {
                target = resolved;
            }
        }
        if (target.find_first_of("\t\n") != std::string::npos) {
            fputs("ank: dosya adında sekme ya da satır sonu olamaz\n", stderr);
            return 1;
        }
        // Windows programı: servis yalnızca katmanı kurar, program kullanıcının yetkisiyle açılır
        const std::string extension = target.size() > 4 ? target.substr(target.size() - 4) : "";
        if (name == "kur" && (strcasecmp(extension.c_str(), ".exe") == 0 ||
                              strcasecmp(extension.c_str(), ".msi") == 0)) {
            if (getuid() == 0) {
                fputs("ank: Windows programları root olarak kurulmaz\n", stderr);
                return 1;
            }
            windowsFile = target;
            if (access("/var/lib/ankaros/katmanlar/windows/surum", F_OK) == 0)
                return openWindowsFile(windowsFile);
            command[0] = "katman-kur";
            target = "windows";
            puts("Windows katmanı kurulacak (yaklaşık 3 GB yer kaplar).");
        }
        command.push_back(target);
        if (getuid() != 0) {
            const std::string password = readPassword();
            if (password.find('\t') != std::string::npos) {
                fputs("ank: şifre yanlış\n", stderr);
                return 1;
            }
            command.push_back(password);
        }
        puts(name == "kur" ? "Kuruluyor..." : "Kaldırılıyor...");
        fflush(stdout);
    } else if (name != "liste" || argc != 2) {
        return usage();
    }

    std::vector<std::string> lines;
    // İlerleme yalnızca terminalde: çıktı bir dosyaya ya da betiğe gidiyorsa karışmasın
    const bool watch = (name == "kur" || name == "kaldir") && isatty(STDERR_FILENO);
    const pid_t watcher = watch ? fork() : -1;
    if (watcher == 0) {
        showProgress();
        _exit(0);
    }
    const std::string error = request(appsSocketPath, command, lines);
    if (watcher > 0) {
        kill(watcher, SIGKILL);
        waitpid(watcher, nullptr, 0);
        fputs("\r\033[K", stderr);
    }
    if (!error.empty()) {
        fprintf(stderr, "ank: %s\n", error.c_str());
        return 1;
    }
    if (!windowsFile.empty())
        return openWindowsFile(windowsFile);
    for (const std::string &line : lines) {
        // paket, uygulama adı (boş olabilir) ve listede katman
        std::string fields[3];
        size_t start = 0;
        for (std::string &field : fields) {
            const size_t tab = std::min(line.find('\t', start), line.size());
            field = line.substr(start, tab - start);
            start = std::min(tab + 1, line.size());
        }
        const std::string &package = fields[0];
        const std::string &app = fields[1];
        if (name == "kur")
            printf("Kuruldu: %s\n", app.empty()
                                        ? (package + " (başlat panelinde uygulaması yok)").c_str()
                                        : app.c_str());
        else
            printf("%s  %s  (%s)\n", package.c_str(), app.c_str(), fields[2].c_str());
    }
    if (name == "liste" && lines.empty())
        puts("ank ile kurulmuş paket yok.");
    if (name == "kaldir")
        printf("Kaldırıldı: %s\n", argv[2]);
    return 0;
}
