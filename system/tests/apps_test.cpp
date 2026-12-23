#include "appicon.h"
#include "appimage.h"
#include "appstore.h"
#include "check.h"
#include "progress.h"
#include "windowsapp.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace ankaros;

static void recognizesPackages()
{
    CHECK(packageKind("code_arm64.deb") == PackageKind::Deb);
    CHECK(packageKind("/tmp/UYGULAMA.DEB") == PackageKind::Deb);
    CHECK(packageKind("a.rpm") == PackageKind::Rpm);
    CHECK(packageKind("a.AppImage") == PackageKind::AppImage);
    CHECK(packageKind("kurulum.exe") == PackageKind::Exe);
    CHECK(packageKind("belge.pdf") == PackageKind::Unknown);
    CHECK(packageKind("deb") == PackageKind::Unknown);

    CHECK(validPackageName("foot", PackageKind::Deb));
    CHECK(validPackageName("libstdc++6", PackageKind::Deb));
    CHECK(!validPackageName("a", PackageKind::Deb));
    CHECK(!validPackageName("-x", PackageKind::Deb));
    CHECK(!validPackageName("Foot", PackageKind::Deb));
    CHECK(!validPackageName("../etc", PackageKind::Deb));
    CHECK(!validPackageName("a b", PackageKind::Deb));
}

static void readsStore()
{
    const auto store = parseStore("# yorum\n"
                                  "firefox\tFirefox\tfirefox-esr firefox-esr-l10n-tr\tWeb\n"
                                  "bozuk\tBozuk\t-o\n"
                                  "eksik\n\n"
                                  "vlc\tVLC\tvlc\n");
    CHECK_EQ(store.size(), 2u);
    CHECK_EQ(store[0].packages.size(), 2u);
    CHECK_EQ(findStoreEntry(store, "firefox")->name, "Firefox");
    CHECK_EQ(findStoreEntry(store, "firefox-esr")->id, "firefox");
    CHECK(!findStoreEntry(store, "firefox-esr-l10n-tr"));

    CHECK_EQ(parseStoreRequest("firefox,vlc,firefox").size(), 2u);
    CHECK(parseStoreRequest("").empty());
    // Komut satırına verilen adlar: seçenek ya da yol olamaz
    CHECK(parseStoreRequest("vlc,-o=x").empty());
    CHECK(parseStoreRequest("vlc,/etc/passwd").empty());
}

static void readsDesktopFiles()
{
    const DesktopEntry entry = parseDesktopEntry("# yorum\r\n"
                                                 "[Desktop Entry]\r\n"
                                                 "Type=Application\r\n"
                                                 "Name=Text Editor\r\n"
                                                 "Name[tr]=Metin Düzenleyici\r\n"
                                                 "Exec=/usr/bin/code --new %U\r\n"
                                                 "StartupWMClass=Code\r\n"
                                                 "Icon=vscode\r\n"
                                                 "\r\n"
                                                 "[Desktop Action yeni]\r\n"
                                                 "Name=Yeni Pencere\r\n"
                                                 "Exec=/usr/bin/code --yeni\r\n");
    CHECK(entry.application);
    CHECK(!entry.terminal);
    CHECK(!entry.hidden);
    CHECK_EQ(entry.name, "Metin Düzenleyici");
    CHECK_EQ(entry.exec, "/usr/bin/code --new %U");
    CHECK_EQ(entry.wmClass, "Code");
    CHECK_EQ(entry.icon, "vscode");

    CHECK(parseDesktopEntry("[Desktop Entry]\nNoDisplay=true\n").hidden);
    CHECK(parseDesktopEntry("[Desktop Entry]\nHidden=true\n").hidden);
    CHECK(parseDesktopEntry("[Desktop Entry]\nTerminal=true\n").terminal);
    CHECK(!parseDesktopEntry("[Desktop Entry]\nType=Link\n").application);

    CHECK_EQ(cleanExec("foot"), "foot");
    CHECK_EQ(cleanExec("code %F"), "code");
    CHECK_EQ(cleanExec("uyg --a %u --b"), "uyg --a --b");
    CHECK_EQ(cleanExec("uyg --yuzde=100%%"), "uyg --yuzde=100%");
    CHECK_EQ(cleanExec(""), "");
}

static void makesAppRecords()
{
    DesktopEntry entry;
    entry.application = true;
    entry.name = "Code";
    entry.exec = "code %F";
    entry.wmClass = "Code-Win";
    const InstalledApp app = makeInstalledApp("code", "debian", "code", entry);
    CHECK_EQ(app.name, "Code");
    CHECK_EQ(app.command, "ankaros-katman debian -- code");
    CHECK_EQ(app.appIds.size(), 2u);
    CHECK_EQ(app.appIds[1], "Code-Win");

    // Terminalde çalışanlar ankaros'un Terminal'inde kendi app_id'leriyle açılır
    DesktopEntry terminal = entry;
    terminal.terminal = true;
    const InstalledApp inTerminal = makeInstalledApp("code", "debian", "co de", terminal);
    CHECK_EQ(inTerminal.name, "Code");
    CHECK_EQ(inTerminal.command, "ankaros-terminal --app-id terminal.debian.co_de -e "
                                 "ankaros-katman debian -- code");
    CHECK_EQ(inTerminal.appIds.size(), 1u);
    CHECK_EQ(inTerminal.appIds[0], "terminal.debian.co_de");

    // Başlat panelinde gösterilmeyenler paketi kayıtlı tutar, adı boş kalır
    DesktopEntry noExec = entry;
    noExec.exec = "%U";
    CHECK(makeInstalledApp("code", "debian", "code", noExec).name.empty());
    DesktopEntry notApp = entry;
    notApp.application = false;
    CHECK_EQ(makeInstalledApp("code", "debian", "code", notApp).package, "code");
}

static void savesRecords()
{
    InstalledApp app{"foot",           "debian", "Foot", "ankaros-katman debian -- foot",
                     {"foot", "Foot"}, ""};
    InstalledApp library{"kitaplik", "debian", "", "", {}, ""};
    const auto parsed = parseInstalled(formatInstalled({app, library}));
    CHECK_EQ(parsed.size(), 2u);
    CHECK_EQ(parsed[0].command, "ankaros-katman debian -- foot");
    CHECK_EQ(parsed[0].appIds.size(), 2u);
    CHECK_EQ(parsed[1].package, "kitaplik");
    CHECK(parsed[1].name.empty());
    CHECK(parsed[1].appIds.empty());
    CHECK(parseInstalled("").empty());
    CHECK(parseInstalled("bozuk satır\n").empty());
    // Simge alanı yokken yazılmış eski kayıt da okunur
    const auto old = parseInstalled("foot\tdebian\tFoot\tkomut\tfoot\n");
    CHECK_EQ(old.size(), 1u);
    CHECK(old[0].icon.empty());
    InstalledApp withIcon = app;
    withIcon.icon = "/var/lib/ankaros/simgeler/foot_foot.svg";
    CHECK_EQ(parseInstalled(formatInstalled({withIcon}))[0].icon, withIcon.icon);
    CHECK(formatCatalog({withIcon}).find("\"icon\": \"/var/lib/ankaros/simgeler/foot_foot.svg\"") !=
          std::string::npos);
    CHECK(formatCatalog({app}).find("icon") == std::string::npos);

    // Adı olmayan paket listeye girmez, özel karakterler kaçırılır
    InstalledApp quoted{"q", "debian", "A \"B\" \\C", "k", {"id"}, ""};
    CHECK_EQ(formatCatalog({library}), "{\n    \"apps\": []\n}\n");
    CHECK_EQ(formatCatalog({library, quoted}),
             "{\n    \"apps\": [\n        { \"name\": \"A \\\"B\\\" \\\\C\", \"command\": \"k\", "
             "\"appIds\": [\"id\"] }\n    ]\n}\n");
}

namespace fs = std::filesystem;

static void write(const fs::path &path, const std::string &data)
{
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << data;
}

// Geçerli bir PNG başlığı (imza + IHDR) ve verilen boyut
static std::string pngHeader(unsigned width = 64, unsigned height = 64)
{
    std::string data = "\x89PNG\r\n\x1a\n";
    data += std::string("\0\0\0\x0d", 4) + "IHDR";
    for (const unsigned value : {width, height}) {
        for (int shift = 24; shift >= 0; shift -= 8)
            data += static_cast<char>((value >> shift) & 0xff);
    }
    return data + std::string(8, '\0');
}

static void findsIcons()
{
    char pattern[] = "/tmp/ankaros-simge-test-XXXXXX";
    CHECK(mkdtemp(pattern) != nullptr);
    const fs::path root = fs::path(pattern) / "kok";
    const std::string png = pngHeader();
    const std::string svg = "<?xml version=\"1.0\"?><svg xmlns=\"http://www.w3.org/2000/svg\"/>";

    // SVG küçük PNG'den önce, büyük PNG'den sonra gelir
    write(root / "usr/share/icons/hicolor/scalable/apps/uyg.svg", svg);
    write(root / "usr/share/icons/hicolor/48x48/apps/uyg.png", png);
    auto icon = readIcon(root, "uyg");
    CHECK(icon && icon->extension == "svg" && icon->data == svg);
    write(root / "usr/share/icons/hicolor/128x128/apps/uyg.png", pngHeader(128, 128));
    icon = readIcon(root, "uyg");
    CHECK(icon && icon->data == pngHeader(128, 128));

    // PNG'lerden en büyüğü seçilir
    write(root / "usr/share/icons/hicolor/48x48/apps/png.png", pngHeader(48, 48));
    write(root / "usr/share/icons/hicolor/256x256/apps/png.png", pngHeader(256, 256));
    write(root / "usr/share/icons/hicolor/128x128/apps/png.png", pngHeader(128, 128));
    icon = readIcon(root, "png");
    CHECK(icon && icon->extension == "png" && icon->data == pngHeader(256, 256));

    // En son pixmaps denenir
    write(root / "usr/share/pixmaps/eski.png", png);
    CHECK(readIcon(root, "eski").has_value());

    // Mutlak yol katman köküne göre çözülür
    write(root / "opt/uyg/logo.png", png);
    icon = readIcon(root, "/opt/uyg/logo.png");
    CHECK(icon && icon->extension == "png");

    // Simge yoksa, tür yanlışsa ya da içerik resim değilse bulunamaz
    CHECK(!readIcon(root, "yok").has_value());
    CHECK(!readIcon(root, "").has_value());
    write(root / "usr/share/pixmaps/sahte.png", "resim degil");
    CHECK(!readIcon(root, "sahte").has_value());
    write(root / "opt/uyg/logo.xpm", png);
    CHECK(!readIcon(root, "/opt/uyg/logo.xpm").has_value());

    // Katman kökünün dışına çıkış reddedilir
    write(fs::path(pattern) / "gizli.png", png);
    CHECK(!readIcon(root, "/../gizli.png").has_value());
    CHECK(!readIcon(root, "/opt/../../gizli.png").has_value());
    CHECK(!readIcon(root, "../gizli").has_value());
    CHECK(!readIcon(root, "..").has_value());

    // Sembolik bağlantı izlenmez: dosya da, klasör de
    fs::create_symlink(fs::path(pattern) / "gizli.png", root / "usr/share/pixmaps/baglanti.png");
    CHECK(!readIcon(root, "baglanti").has_value());
    fs::create_symlink(pattern, root / "usr/share/kacis");
    CHECK(!readIcon(root, "/usr/share/kacis/gizli.png").has_value());

    // NUL ile yol kaçışı: "..\0x" karşılaştırmayı geçip ".." olarak açılmasın
    CHECK(!readIcon(root, std::string("/..\0a/..\0a/gizli.png", 21)).has_value());
    CHECK(!readIcon(root, std::string("/opt/..\0a/..\0a/gizli.png", 25)).has_value());
    CHECK(!readIcon(root, std::string("uyg\0x", 5)).has_value());
    CHECK(!readIcon(root, "uy\ng").has_value());
    CHECK(!readRootFile(root, std::string("/opt/uyg/logo.png\0.x", 20), maxIconSize).has_value());
    CHECK(readRootFile(root, "//opt///uyg/./logo.png", maxIconSize) == std::nullopt);
    CHECK(readRootFile(root, "//opt///uyg/logo.png", maxIconSize).has_value());

    // SVG: DTD, varlık ve dış başvurular reddedilir, "#" ile başlayanlar kabul
    const auto svgWith = [&](const std::string &body) {
        write(root / "usr/share/pixmaps/s.svg",
              "<svg xmlns=\"http://www.w3.org/2000/svg\">" + body + "</svg>");
        return readIcon(root, "s").has_value();
    };
    CHECK(svgWith("<use href=\"#a\"/>"));
    CHECK(svgWith("<use xlink:href='#a'/>"));
    CHECK(!svgWith("<image href=\"file:///etc/passwd\"/>"));
    CHECK(!svgWith("<image xlink:href = \"http://x/y.png\"/>"));
    CHECK(!svgWith("<image href=\"baska.png\"/>"));
    CHECK(!svgWith("<!DOCTYPE svg><g/>"));
    CHECK(!svgWith("<!ENTITY x SYSTEM \"file:///etc/passwd\">"));
    CHECK(!svgWith("<style>@import url(http://x);</style>"));
    CHECK(!svgWith("<rect style=\"fill:url(http://x/a)\"/>"));
    CHECK(svgWith("<rect style=\"fill:url(#g)\"/>"));
    CHECK(!svgWith("<rect style=\"fill:u\\72l(http://x/a)\"/>"));
    CHECK(!svgWith("<foreignObject><p/></foreignObject>"));
    CHECK(!svgWith("<FOREIGNOBJECT/>"));
    CHECK(!svgWith("<audio src=\"x\"/>"));
    CHECK(!svgWith("<audio SRC = 'x'/>"));
    CHECK(svgWith("<desc>srcset yok</desc>"));

    // PNG boyutu sınırı: çok büyük olan atlanır, küçüğü seçilir
    write(root / "usr/share/icons/hicolor/512x512/apps/dev.png", pngHeader(60000, 60000));
    write(root / "usr/share/icons/hicolor/64x64/apps/dev.png", pngHeader(64, 64));
    icon = readIcon(root, "dev");
    CHECK(icon && icon->data == pngHeader(64, 64));
    write(root / "usr/share/pixmaps/dev2.png", pngHeader(0, 10));
    CHECK(!readIcon(root, "dev2").has_value());

    // .desktop gibi dosyalar için bağlantı izlenmez, boyut sınırı uygulanır
    write(root / "usr/share/applications/a.desktop", "[Desktop Entry]\n");
    CHECK(readRootFile(root, "/usr/share/applications/a.desktop", 64 * 1024).has_value());
    CHECK(!readRootFile(root, "/usr/share/applications/a.desktop", 4).has_value());
    CHECK_EQ(listRootFiles(root, "/usr/share/applications", ".desktop").size(), 1u);
    CHECK_EQ(listRootFiles(root, "usr/share/applications", ".desktop").front(), "a.desktop");
    CHECK(listRootFiles(root, "usr/share/applications", ".png").empty());
    CHECK(listRootFiles(root, "../", ".desktop").empty());
    CHECK(listRootFiles(root, "yok", ".desktop").empty());
    // Klasör bağlantısı izlenmez
    fs::create_directory_symlink(root / "usr/share/applications", root / "bag");
    CHECK(listRootFiles(root, "bag", ".desktop").empty());
    fs::create_symlink("/dev/zero", root / "usr/share/applications/zero.desktop");
    CHECK(!readRootFile(root, "/usr/share/applications/zero.desktop", 64 * 1024).has_value());
    fs::create_symlink(fs::path(pattern) / "gizli.png", root / "usr/share/applications/h.desktop");
    CHECK(!readRootFile(root, "/usr/share/applications/h.desktop", 64 * 1024).has_value());

    // Normal dosya olmalı ve sınırı aşmamalı
    fs::create_directories(root / "usr/share/pixmaps/klasor.png");
    CHECK(!readIcon(root, "klasor").has_value());
    write(root / "usr/share/pixmaps/buyuk.png", png + std::string(maxIconSize, 'x'));
    CHECK(!readIcon(root, "buyuk").has_value());

    std::error_code ignored;
    fs::remove_all(pattern, ignored);
}

static void namesIconFiles()
{
    CHECK(safeIconFile("foot_foot-0123456789ab.svg"));
    CHECK(!safeIconFile(""));
    CHECK(!safeIconFile("."));
    CHECK(!safeIconFile(".."));
    CHECK(!safeIconFile("../x"));
    CHECK(!safeIconFile("a/b"));
    CHECK(!safeIconFile(std::string("a\0b", 3)));
    CHECK(!safeIconFile("a\nb"));

    // Temizlenince aynı olan çiftler farklı ad alır
    CHECK(iconFileName("a", "b c", "png") != iconFileName("a", "b_c", "png"));
    CHECK(iconFileName("ab", "c", "png") != iconFileName("a", "bc", "png"));
    CHECK_EQ(iconFileName("foot", "foot", "svg"), iconFileName("foot", "foot", "svg"));
    CHECK(safeIconFile(iconFileName("p", "../../etc/x y\n", "png")));
    CHECK(safeIconFile(iconFileName("p", std::string(500, 'a'), "png")));

    // FNV-1a standart test vektörleri
    CHECK_EQ(fnv1a(""), 0xcbf29ce484222325ull);
    CHECK_EQ(fnv1a("a"), 0xaf63dc4c8601ec8cull);
    CHECK_EQ(fnv1a("foobar"), 0x85944171f73967e8ull);

    // NUL içeren .desktop dosyası tümden reddedilir (bölüm başlığı atlatmasıyla ana girişe
    // yazılmasın)
    const DesktopEntry nul =
        parseDesktopEntry(std::string("[Desktop Entry]\nType=Application\nName=Uyg\nExec=uyg\n"
                                      "[Desktop Action x\0y]\nName=Kotu\nExec=kotu\n",
                                      92));
    CHECK(nul.name.empty());
    CHECK(nul.exec.empty());
    CHECK(!nul.application);
    CHECK(parseDesktopEntry(std::string("[Desktop Entry]\nIcon=/..\0a/x.png\n", 33)).icon.empty());
}

void cleansText()
{
    CHECK_EQ(cleanText("Çizim 日本 😀"), "Çizim 日本 😀");
    CHECK_EQ(cleanText("a\tb\nc\x1b[31m\x7f"), "a b c [31m ");
    CHECK_EQ(cleanText("a\xff"
                       "b\xc3"),
             "a?b?");
    // Aşırı uzun yazım, vekil çift, C1 kontrol karakteri
    CHECK_EQ(cleanText("\xc0\xaf"), "??");
    CHECK_EQ(cleanText("\xed\xa0\x80"), "???");
    CHECK_EQ(cleanText("\xc2\x9b"), " ");
    CHECK_EQ(cleanText(std::string(300, 'a')).size(), 256u);
    // Kesme bir harfin ortasına gelmez
    CHECK_EQ(cleanText("aç", 2), "a");
    const DesktopEntry entry = parseDesktopEntry("[Desktop Entry]\nType=Application\n"
                                                 "Name=\xff\nExec=a\nStartupWMClass=\xfe\n");
    CHECK_EQ(makeInstalledApp("p", "debian", "k", entry).name, "?");
    CHECK_EQ(makeInstalledApp("p", "debian", "k", entry).appIds.back(), "?");
}

void knowsLayers()
{
    CHECK_EQ(std::string(layerFor(PackageKind::Deb)->name), "debian");
    CHECK_EQ(std::string(layerFor(PackageKind::Rpm)->name), "fedora");
    CHECK_EQ(std::string(layerFor(PackageKind::AppImage)->name), "debian");
    CHECK_EQ(std::string(layerFor(PackageKind::Exe)->name), "windows");
    CHECK(usesApt(*layerNamed("windows")));
    CHECK(!usesApt(*layerNamed("fedora")));
    CHECK(layerNamed("fedora")->kind == PackageKind::Rpm);
    CHECK(!layerNamed("arch"));
    CHECK(!layerNamed(""));

    CHECK(validPackageName("NetworkManager", PackageKind::Rpm));
    CHECK(validPackageName("python3-a_b", PackageKind::Rpm));
    CHECK(validPackageName("R", PackageKind::Rpm));
    CHECK(!validPackageName("NetworkManager", PackageKind::Deb));
    CHECK(!validPackageName("--root=x", PackageKind::Rpm));
    CHECK(!validPackageName("a/b", PackageKind::Rpm));
    CHECK(!validPackageName("a b", PackageKind::Rpm));
    CHECK(!validPackageName("", PackageKind::Rpm));

    const std::vector<InstalledApp> installed = {{"code", "debian", "VS Code", "x", {}, ""},
                                                 {"rg", "debian", "", "", {}, ""}};
    std::vector<InstalledApp> added = {{"code", "fedora", "VS Code", "y", {}, ""},
                                       {"foot", "fedora", "Foot", "z", {}, ""},
                                       {"jq", "fedora", "", "", {}, ""}};
    makeNamesUnique(added, installed, "Fedora 45");
    CHECK_EQ(added[0].name, "VS Code (Fedora 45)");
    CHECK_EQ(added[1].name, "Foot");
    CHECK_EQ(added[2].name, "");
}

// 5000 baytlık bir AppImage: bölüm tablosu 1000'de, squashfs verilen yerde
std::string fakeAppImage(uint8_t type, uint16_t machine, uint64_t lastSectionEnd, size_t squashfs)
{
    std::string file(5000, '\0');
    const auto put = [&](size_t offset, uint64_t value, size_t size) {
        for (size_t i = 0; i < size; ++i)
            file[offset + i] = static_cast<char>(value >> (8 * i) & 0xff);
    };
    file.replace(0, 6,
                 "\x7f"
                 "ELF\x02\x01");
    file.replace(8, 2, "AI");
    put(10, type, 1);
    put(18, machine, 2);
    put(40, 1000, 8);
    put(58, 64, 2);
    put(60, 10, 2);
    put(1000 + 9 * 64 + 24, 100, 8);
    put(1000 + 9 * 64 + 32, lastSectionEnd - 100, 8);
    file.replace(squashfs, 4, "hsqs");
    return file;
}

AppImageInfo readFake(const std::string &file)
{
    const ReadAt readAt = [&file](uint64_t offset, size_t size) {
        return offset < file.size() ? file.substr(offset, size) : std::string();
    };
    return readAppImage(readAt, file.size(), 183);
}

void readsAppImages()
{
    // Tablo sonda, son bölüm sonda
    CHECK_EQ(readFake(fakeAppImage(2, 183, 900, 1640)).offset, 1640u);
    CHECK_EQ(readFake(fakeAppImage(2, 183, 2000, 2000)).offset, 2000u);
    CHECK(readFake(fakeAppImage(2, 183, 900, 1640)).error.empty());
    // Eski tür, başka işlemci, squashfs yerinde değil, dosya dışını gösteren bölüm
    CHECK(!readFake(fakeAppImage(1, 183, 900, 1640)).error.empty());
    CHECK(!readFake(fakeAppImage(2, 62, 900, 1640)).error.empty());
    CHECK(!readFake(fakeAppImage(2, 183, 900, 3000)).error.empty());
    CHECK_EQ(readFake(fakeAppImage(2, 183, ~0ull, 1640)).offset, 1640u);
    const std::string good = fakeAppImage(2, 183, 900, 1640);
    for (const size_t size : {0, 10, 63, 64, 1000, 1600, 1640, 1642})
        CHECK(!readFake(good.substr(0, size)).error.empty());
    std::string table = good;
    table.replace(40, 8, std::string(8, '\xff'));
    CHECK(!readFake(table).error.empty());
    CHECK(!readFake(std::string(5000, 'x')).error.empty());

    CHECK_EQ(appImageTitle("/ev/Obsidian-1.9.2-arm64.AppImage"), "Obsidian");
    CHECK_EQ(appImageTitle("LM-Studio-0.3.5-arm64.AppImage"), "LM-Studio");
    CHECK_EQ(appImageTitle("nvim-linux-arm64.appimage"), "nvim");
    CHECK_EQ(appImageTitle("OpenRGB_v0.9_aarch64.AppImage"), "OpenRGB");
    CHECK_EQ(appImageTitle("7zip.AppImage"), "7zip");
    CHECK_EQ(appImageTitle(".AppImage"), "AppImage");
    CHECK_EQ(appImagePackage("/ev/LM Studio-0.3.5.AppImage"), "lm-studio.appimage");
    CHECK_EQ(appImagePackage("../..AppImage"), "");
    CHECK(validPackageName(appImagePackage("Obsidian-1.AppImage"), PackageKind::Deb));
    CHECK(isAppImagePackage("obsidian.appimage"));
    CHECK(!isAppImagePackage("obsidian"));
    CHECK(!isAppImagePackage(".appimage"));

    CHECK(appImagePackage("Çizim.AppImage") != appImagePackage("Şizim.AppImage"));
    CHECK(validPackageName(appImagePackage("Çizim.AppImage"), PackageKind::Deb));

    CHECK_EQ(appImageCommand("AppRun --no-sandbox %U", "/a"), "env APPDIR=/a /a/AppRun %U");
    CHECK_EQ(appImageCommand("", "/a"), "env APPDIR=/a /a/AppRun");
    CHECK_EQ(appImageCommand("env GDK_BACKEND=x11 uygulama --x", "/a"),
             "env APPDIR=/a GDK_BACKEND=x11 /a/AppRun --x");
    CHECK_EQ(appImageCommand("\"/opt/Benim App/app\" --x \"iki söz\"", "/a"),
             "env APPDIR=/a /a/AppRun --x \"iki söz\"");
    CHECK_EQ(appImageCommand("\"/opt/yarim --x", "/a"), "env APPDIR=/a /a/AppRun");
    CHECK_EQ(parseDesktopEntry("[Desktop Entry]\nX-AppImage-Version=1.9.2\n").version, "1.9.2");
}

void readsProgress()
{
    CHECK_EQ(plainPercent("42").value_or(-1), 42);
    CHECK_EQ(plainPercent("  7%").value_or(-1), 7);
    CHECK(!plainPercent("101"));
    CHECK(!plainPercent("-1"));
    CHECK(!plainPercent(""));
    CHECK(!plainPercent("12 dosya"));
    CHECK_EQ(dnfPercent("[ 63/104] ilbc-0:3.0.4-21.fc45  100% | 99.5 KiB/s").value_or(-1), 60);
    CHECK_EQ(dnfPercent("[104/104] Toplam 100% |").value_or(-1), 100);
    CHECK(!dnfPercent("[5/0] x"));
    CHECK(!dnfPercent("[9/3] x"));
    CHECK(!dnfPercent("[a/b] x"));
    CHECK(!dnfPercent("[/] x"));
    CHECK(!dnfPercent("[99999999999999/99999999999999] x"));
    CHECK(!dnfPercent("Tamamlandı!"));
    CHECK_EQ(shortPackageName("/a/code-1.151.1-1797.el8.aarch64.rpm"), std::string("code"));
    CHECK_EQ(shortPackageName("/a/google-chrome-stable-1.2-1.aarch64.rpm"),
             std::string("google-chrome-stable"));
    CHECK_EQ(shortPackageName("/a/zoom.rpm"), std::string("zoom"));

    CHECK_EQ(curlPercent("#######              45.2%").value_or(-1), 45);
    CHECK_EQ(curlPercent("######################## 100.0%").value_or(-1), 100);
    CHECK_EQ(curlPercent("  0.0%").value_or(-1), 0);
    CHECK(!curlPercent(""));
    CHECK(!curlPercent("%"));
    CHECK(!curlPercent("disk doluluk 95%"));
    CHECK(!curlPercent("#=#=-  #"));

    CHECK_EQ(aptPercent("dlstatus:1:12.5:Retrieving file 1 of 8").value_or(-1), 12);
    CHECK_EQ(aptPercent("dlstatus:3:20:Retrieving file 3 of 8").value_or(-1), 20);
    CHECK_EQ(aptPercent("pmstatus:foot:45.4545:Unpacking foot (arm64)").value_or(-1), 45);
    CHECK_EQ(aptPercent("pmstatus:libc6:arm64:60.0:Configuring libc6").value_or(-1), 60);
    CHECK(!aptPercent("pmstatus:foot"));
    CHECK(!aptPercent("dlstatus:"));
    CHECK(!aptPercent("Get:1 http://deb.debian.org/debian trixie"));

    CHECK_EQ(shortPackageName("/home/a/code_1.2_arm64.deb"), std::string("code"));
    CHECK_EQ(shortPackageName("/home/a/zoom.deb"), std::string("zoom"));
    CHECK_EQ(shortPackageName("/home/a/_x.deb"), std::string("paket"));
}

static void readsWindowsShortcuts()
{
    using Arguments = std::vector<std::string>;
    // Wine'ın yazdığı biçim (winemenubuilder)
    const std::string exec = "env WINEPREFIX=\"/run/ankaros/windows/1000/onek\" wine "
                             "C:\\\\\\\\Start\\\\ Menu\\\\\\\\7-Zip.lnk %f";
    CHECK(desktopArguments(exec) == (Arguments{"env", "WINEPREFIX=/run/ankaros/windows/1000/onek",
                                               "wine", "C:\\Start Menu\\7-Zip.lnk"}));
    CHECK(desktopArguments("a \"b c\" 100%% %U d") == (Arguments{"a", "b c", "100%", "d"}));
    CHECK(desktopArguments("a \"b").empty());
    CHECK(desktopArguments("").empty());

    CHECK(validShortcutId("wine/Programs/7-Zip/7-Zip File Manager"));
    CHECK(!validShortcutId("../x"));
    CHECK(!validShortcutId("wine/../../x"));
    CHECK(!validShortcutId("/etc/x"));
    CHECK(!validShortcutId("a\"b"));
    CHECK(!validShortcutId("wine//x"));

    DesktopEntry entry;
    entry.application = true;
    entry.name = "7-Zip File Manager";
    entry.exec = exec;
    entry.wmClass = "7zfm.exe";
    const InstalledApp app = makeWindowsApp("wine/Programs/7-Zip/7-Zip File Manager", entry);
    CHECK_EQ(app.name, entry.name);
    CHECK_EQ(app.command, std::string("ankaros-windows --kisayol "
                                      "\"wine/Programs/7-Zip/7-Zip File Manager\""));
    CHECK(app.appIds == Arguments{"7zfm.exe"});
    entry.name = "Uninstall 7-Zip";
    CHECK(makeWindowsApp("wine/Programs/x", entry).name.empty());

    CHECK(isWindowsFile("Kurulum.EXE"));
    CHECK(isWindowsFile("a.msi"));
    CHECK(!isWindowsFile("a.deb"));
}

int main()
{
    readsWindowsShortcuts();
    cleansText();
    knowsLayers();
    readsAppImages();
    readsProgress();
    recognizesPackages();
    readsStore();
    readsDesktopFiles();
    makesAppRecords();
    savesRecords();
    findsIcons();
    namesIconFiles();
    return check::result("apps_test");
}
