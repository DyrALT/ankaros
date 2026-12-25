// ankarosctl: ankaros-init'i denetler. Kullanım: ankarosctl help
#include "protocol.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <strings.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

namespace {

const char *usage =
    "Kullanım: ankarosctl <komut>\n"
    "\n"
    "  status                  servislerin durumu\n"
    "  start|stop|restart AD   servisi başlat, durdur, yeniden başlat (root)\n"
    "  poweroff | reboot       sistemi kapat, yeniden başlat (root)\n"
    "  boot                    açılışta her adımın süresi\n"
    "  mark AD                 açılış süresine bir işaret ekle (ör. masaüstünün ilk karesi)\n"
    "  session passwd          oturumdaki kullanıcının şifresini değiştir (şifreler stdin'den)\n"
    "  network status          ağın durumu\n"
    "  network wifi            çevredeki ve kayıtlı Wi-Fi ağları\n"
    "  network wifi connect AD ağa bağlan (şifre stdin'den, kayıtlı ya da açık ağda boş)\n"
    "  network wifi forget AD | on | off | scan\n"
    "  network wifi autoconnect AD yes|no\n"
    "  disk status             takılı bellekler: bölüm, ad, durum, klasör\n"
    "  disk mount|eject BÖLÜM  belleği aç ya da çıkar (ör. sda1)\n"
    "  updates status          sistem güncellemesinin durumu\n"
    "  updates check | download | cancel | back | automatic yes|no\n";

std::vector<std::string> split(const std::string &line, char separator)
{
    std::vector<std::string> fields;
    size_t start = 0;
    for (;;) {
        const size_t end = line.find(separator, start);
        fields.push_back(line.substr(start, end - start));
        if (end == std::string::npos)
            return fields;
        start = end + 1;
    }
}

// printf'in genişliği bayt sayar, Türkçe harfler iki bayt: genişlik karakter sayısına göre
// doldurulur
std::string pad(const std::string &text, size_t width)
{
    size_t characters = 0;
    for (unsigned char c : text)
        characters += (c & 0xC0) != 0x80;
    return text + std::string(width > characters ? width - characters : 0, ' ');
}

void printStatus(const std::vector<std::string> &lines)
{
    printf("%s %s %7s  %s\n", pad("SERVİS", 22).c_str(), pad("DURUM", 24).c_str(), "PID",
           "AÇIKLAMA");
    for (const std::string &line : lines) {
        const auto f = split(line, '\t');
        if (f.size() < 5)
            continue;
        std::string state = f[1];
        if (f[3] != "0")
            state += " (" + f[3] + ")";
        printf("%s %s %7s  %s\n", pad(f[0], 22).c_str(), pad(state, 24).c_str(), f[2].c_str(),
               f[4].c_str());
    }
}

// Açılış raporu. Zamanlar çekirdeğin saati başladığından beri geçen saniyedir. Son satır makinece
// de okunur (qemu-test.py, CI): "Toplam: çekirdek X sn, servisler Y sn, masaüstü Z sn".
void printBoot(const std::vector<std::string> &lines)
{
    double kernel = -1;
    double servicesReady = 0;
    double desktop = -1;
    printf("%s %9s %9s %9s\n", pad("ADIM", 24).c_str(), "BAŞLADI", "HAZIR", "SÜRE");
    for (const std::string &line : lines) {
        const auto f = split(line, '\t');
        if (f[0] == "kernel" && f.size() >= 2) {
            kernel = atof(f[1].c_str());
            printf("%s %9.3f %9.3f %9.3f\n", pad("çekirdek", 24).c_str(), 0.0, kernel, kernel);
        } else if (f[0] == "service" && f.size() >= 5) {
            const double started = atof(f[2].c_str());
            const double ready = atof(f[3].c_str());
            if (started < 0) {
                printf("%s %9s %9s %9s  %s\n", pad(f[1], 24).c_str(), "-", "-", "-", f[4].c_str());
            } else if (ready >= 0) {
                printf("%s %9.3f %9.3f %9.3f\n", pad(f[1], 24).c_str(), started, ready,
                       ready - started);
                servicesReady = std::max(servicesReady, ready);
            } else {
                printf("%s %9.3f %9s %9s  %s\n", pad(f[1], 24).c_str(), started, "-", "-",
                       f[4].c_str());
            }
        } else if (f[0] == "mark" && f.size() >= 3) {
            const double at = atof(f[2].c_str());
            printf("%s %9s %9.3f\n", pad("◆ " + f[1], 24).c_str(), "", at);
            if (desktop < 0 && (f[1] == "masaüstü" || f[1] == "giriş ekranı"))
                desktop = at;
        }
    }
    printf("\nToplam: çekirdek %.2f sn, servisler %.2f sn, ", kernel, servicesReady);
    if (desktop >= 0)
        printf("masaüstü %.2f sn\n", desktop);
    else
        printf("masaüstü henüz çizilmedi\n");
}

termios savedTerminal;
constexpr int terminalSignals[] = {SIGINT, SIGTERM, SIGHUP, SIGQUIT};

void restoreTerminal(int signal)
{
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &savedTerminal);
    _exit(128 + signal);
}

// Şifreyi okur. Terminalse yankı kapatılır, değilse stdin'den bir satır alınır. Şifre komut satırı
// argümanı olarak alınmaz: ps ve /proc/*/cmdline herkese gösterir.
bool readPassword(const char *prompt, std::string &password)
{
    const bool terminal = isatty(STDIN_FILENO);
    termios hidden;
    bool hiding = false;
    if (terminal) {
        fputs(prompt, stderr);
        fflush(stderr);
        if (tcgetattr(STDIN_FILENO, &savedTerminal) == 0) {
            hidden = savedTerminal;
            hidden.c_lflag &= ~static_cast<tcflag_t>(ECHO);
            // Ctrl-C ile çıkılırsa terminal yankısız kalmasın
            for (int s : terminalSignals)
                signal(s, restoreTerminal);
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &hidden);
            hiding = true;
        }
    }
    const bool ok = static_cast<bool>(std::getline(std::cin, password));
    if (hiding) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &savedTerminal);
        for (int s : terminalSignals)
            signal(s, SIG_DFL);
    }
    if (terminal)
        fputc('\n', stderr);
    if (!password.empty() && password.back() == '\r')
        password.pop_back();
    return ok;
}

// Protokol alanları sekmeyle ayrılır, boş alanlar atlanır: bu şifreler komutu bozar
const char *passwordProblem(const std::string &password)
{
    if (password.empty())
        return "şifre boş olamaz";
    if (password.find_first_of(std::string("\t\r\n\0", 4)) != std::string::npos)
        return "şifre sekme, satır sonu ya da NUL içeremez";
    return nullptr;
}

// Şifreler iş bitince bellekten silinir (derleyici silmeyi atlamasın diye explicit_bzero)
void wipe(std::string &secret)
{
    explicit_bzero(secret.data(), secret.size());
    secret.clear();
}

struct Wiper
{
    std::vector<std::string *> secrets;
    ~Wiper()
    {
        for (std::string *secret : secrets)
            wipe(*secret);
    }
};

// "session passwd": eski şifre, yeni şifre (terminalde bir de tekrarı) okunup komuta çevrilir
bool readPasswordCommand(std::vector<std::string> &command)
{
    std::string current;
    std::string next;
    std::string repeat;
    Wiper wiper{{&current, &next, &repeat}};
    const bool terminal = isatty(STDIN_FILENO);
    if (!readPassword("Eski şifre: ", current) || !readPassword("Yeni şifre: ", next) ||
        (terminal && !readPassword("Yeni şifre (tekrar): ", repeat))) {
        fputs("ankarosctl: şifreler okunamadı\n", stderr);
        return false;
    }
    if (terminal && next != repeat) {
        fputs("ankarosctl: yeni şifreler aynı değil\n", stderr);
        return false;
    }
    for (const std::string *password : {&current, &next}) {
        if (const char *problem = passwordProblem(*password)) {
            fprintf(stderr, "ankarosctl: %s\n", problem);
            return false;
        }
    }
    command = {"passwd", current, next};
    return true;
}

// Wi-Fi komutlarında ağ adı servise onaltılık gider (ad boşluk, sekme, her türlü bayt içerebilir),
// şifre "session passwd"deki gibi stdin'den okunur
bool prepareWifiCommand(std::vector<std::string> &command)
{
    if (command.size() < 3)
        return true;
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    for (unsigned char c : command[2]) {
        hex += digits[c >> 4];
        hex += digits[c & 15];
    }
    command[2] = hex;
    if (command[1] != "connect")
        return true;
    if (command.size() > 3) {
        fputs("ankarosctl: şifre argüman olarak verilmez (ps'te görünür), stdin'den okunur\n",
              stderr);
        return false;
    }
    std::string password;
    if (readPassword("Şifre (açık ya da kayıtlı ağ için boş): ", password) && !password.empty())
        command.push_back(password);
    wipe(password);
    return true;
}

void printWifi(const std::vector<std::string> &lines)
{
    printf("%s %s %s %s\n", pad("AĞ", 32).c_str(), pad("SİNYAL", 8).c_str(),
           pad("GÜVENLİK", 12).c_str(), "KAYITLI");
    for (const std::string &line : lines) {
        const auto f = split(line, '\t');
        if (f[0] == "wifi.network" && f.size() >= 6)
            printf("%s %s %s %s\n", pad(f[2], 32).c_str(), pad(f[3] + "/3", 8).c_str(),
                   pad(f[4], 12).c_str(), f[5] == "1" ? "evet" : "");
    }
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 2 || strcmp(argv[1], "help") == 0 || strcmp(argv[1], "--help") == 0) {
        fputs(usage, argc < 2 ? stderr : stdout);
        return argc < 2 ? 2 : 0;
    }
    const bool session = strcmp(argv[1], "session") == 0;
    const bool network = strcmp(argv[1], "network") == 0;
    const bool disk = strcmp(argv[1], "disk") == 0;
    const bool updates = strcmp(argv[1], "updates") == 0;
    std::vector<std::string> command(argv + (session || network || disk || updates ? 2 : 1),
                                     argv + argc);
    if (command.empty()) {
        fputs(usage, stderr);
        return 2;
    }
    if (session && command[0] == "passwd") {
        if (command.size() > 1) {
            fputs("ankarosctl: şifreler argüman olarak verilmez (ps'te görünürler), stdin'den "
                  "okunur\n",
                  stderr);
            return 2;
        }
        if (!readPasswordCommand(command))
            return 1;
    }

    const bool wifi = network && command[0] == "wifi";
    const bool wifiList = wifi && command.size() == 1;
    if (wifiList)
        command = {"status"};
    else if (wifi && !prepareWifiCommand(command))
        return 2;
    std::vector<std::string> lines;
    const char *socketPath = session   ? ankaros::sessionSocketPath
                             : network ? ankaros::networkSocketPath
                             : disk    ? ankaros::disksSocketPath
                             : updates ? ankaros::updatesSocketPath
                                       : ankaros::initSocketPath;
    const std::string error = ankaros::request(socketPath, command, lines);
    if ((session && command[0] == "passwd") || wifi) {
        for (std::string &field : command)
            wipe(field);
    }
    if (!error.empty()) {
        fprintf(stderr, "ankarosctl: %s\n", error.c_str());
        return 1;
    }
    const bool init = !session && !network && !disk && !updates;
    if (wifiList) {
        printWifi(lines);
        return 0;
    }
    if (init && command[0] == "status")
        printStatus(lines);
    else if (init && command[0] == "boot")
        printBoot(lines);
    else
        for (const std::string &line : lines)
            puts(line.c_str());
    return 0;
}
