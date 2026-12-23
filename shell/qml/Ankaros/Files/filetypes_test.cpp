// Dosya türleri, boyut ve tarih yazımı, açacak uygulama (filetypes.h)
#include "filetypes.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <cstdio>

static int failures = 0;
#define CHECK(e)                                                                                   \
    do {                                                                                           \
        if (!(e)) {                                                                                \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s:%d: başarısız: %s\n", __FILE__, __LINE__, #e);                \
        }                                                                                          \
    } while (false)

static QString write(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        ++failures;
    file.write(data);
    return path;
}

int main()
{
    using namespace filetypes;
    CHECK(size(0) == QStringLiteral("0 bayt"));
    CHECK(size(1024) == QStringLiteral("1 KB"));
    CHECK(size(4404019) == QStringLiteral("4,2 MB"));
    CHECK(size(112ll * 1024 * 1024) == QStringLiteral("112 MB"));
    CHECK(size(1024ll * 1024 * 1024 - 1) == QStringLiteral("1 GB"));

    const QDateTime now(QDate(2026, 12, 23), QTime(22, 0));
    CHECK(date(QDateTime(QDate(2026, 12, 23), QTime(9, 5)), now) == QStringLiteral("Bugün 09:05"));
    CHECK(date(QDateTime(QDate(2026, 12, 22), QTime(23, 59)), now) == QStringLiteral("Dün 23:59"));
    CHECK(date(QDateTime(QDate(2026, 12, 1), QTime(1, 0)), now) == QStringLiteral("1 Aralık 2026"));

    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.PDF"))) == QLatin1String("pdf"));
    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.jpg"))) == QLatin1String("image"));
    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.md"))) == QLatin1String("document"));
    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.cpp"))) == QLatin1String("code"));
    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.zip"))) == QLatin1String("archive"));
    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.exe"))) == QLatin1String("package"));
    CHECK(icon(QFileInfo(QStringLiteral("/yok/a.bilinmez"))) == QLatin1String("unknown"));
    CHECK(description(QFileInfo(QStringLiteral("/yok/a.jpg"))) == QStringLiteral("JPEG resmi"));
    CHECK(description(QFileInfo(QStringLiteral("/yok/a.exe"))) ==
          QStringLiteral("Windows programı"));

    CHECK(folded(QStringLiteral("İNDİRILAN Ş")) == QStringLiteral("indirılan ş"));
    CHECK(compareNames(QStringLiteral("dosya 2"), QStringLiteral("Dosya 10")) < 0);
    CHECK(compareNames(QStringLiteral("çam"), QStringLiteral("dal")) < 0);
    CHECK(compareNames(QStringLiteral("cz"), QStringLiteral("ça")) < 0);
    CHECK(compareNames(QStringLiteral("Işık"), QStringLiteral("iz")) < 0);
    CHECK(compareNames(QStringLiteral("a"), QStringLiteral("ab")) < 0);
    CHECK(compareNames(QStringLiteral("AB"), QStringLiteral("ab")) == 0);

    CHECK(desktopMimeTypes(
              "[Desktop Action x]\nMimeType=a/b;\n[Desktop Entry]\nMimeType=c/d;e/f;\n") ==
          QStringList({QStringLiteral("c/d"), QStringLiteral("e/f")}));

    const QTemporaryDir temporary;
    const QString root = temporary.path();
    QDir(root).mkpath(QStringLiteral("katmanlar/debian/kok/usr/share/applications"));
    const QString apps = root + QStringLiteral("/katmanlar/debian/kok/usr/share/applications/");
    write(apps + QStringLiteral("editor.desktop"), "[Desktop Entry]\nMimeType=text/plain;\n");
    write(apps + QStringLiteral("cpp.desktop"), "[Desktop Entry]\nMimeType=text/x-c++src;\n");
    write(apps + QStringLiteral("firefox-esr.desktop"),
          "[Desktop Entry]\nMimeType=text/html;application/pdf;image/png;\n");
    write(apps + QStringLiteral("org.gnome.Papers.desktop"),
          "[Desktop Entry]\nMimeType=application/pdf;\n");
    write(root + QStringLiteral("/uygulamalar.json"), R"({"apps": [
        {"name": "Firefox", "command": "ankaros-katman debian -- firefox-esr", "appIds": ["firefox-esr"]},
        {"name": "Papers", "command": "ankaros-katman debian -- papers",
         "appIds": ["papers", "org.gnome.Papers"]},
        {"name": "Editör", "command": "ankaros-katman debian -- editor", "appIds": ["editor"]},
        {"name": "Kod", "command": "ankaros-terminal --app-id terminal.debian.cpp -e ankaros-katman debian -- cpp",
         "appIds": ["terminal.debian.cpp"]},
        {"name": "Kötü", "command": "ankaros-katman ../.. -- x", "appIds": ["x"]}]})");
    qputenv("ANKAROS_USER_APPS", (root + QStringLiteral("/uygulamalar.json")).toLocal8Bit());
    qputenv("ANKAROS_LAYERS", (root + QStringLiteral("/katmanlar")).toLocal8Bit());
    const QString text = write(root + QStringLiteral("/bir iki.txt"), "merhaba");
    CHECK(openCommand(text) ==
          QStringList({QStringLiteral("ankaros-katman"), QStringLiteral("debian"),
                       QStringLiteral("--"), QStringLiteral("editor"), text}));
    // Türün kendisini açan uygulama, üst türünü açandan önce gelir
    CHECK(openCommand(write(root + QStringLiteral("/a.cpp"), "int main() {}"))
              .contains(QStringLiteral("cpp")));
    CHECK(openCommand(write(root + QStringLiteral("/a.zip"), "x")).isEmpty());

    // Varsayılan: önce kullanıcının seçtiği, seçmediyse kategorinin uygulaması
    qputenv("XDG_CONFIG_HOME", (root + QStringLiteral("/ayar")).toLocal8Bit());
    const QString pdf = write(root + QStringLiteral("/a.pdf"), "%PDF-1.4");
    CHECK(openers(pdf).size() == 2 && openers(pdf).first().name == QLatin1String("Papers"));
    CHECK(!hasChosenOpener(pdf));
    CHECK(setDefaultOpener(pdf, QStringLiteral("firefox-esr.desktop")));
    CHECK(hasChosenOpener(pdf) && openers(pdf).first().name == QLatin1String("Firefox"));
    CHECK(openersFor(*categoryOf(pdf)).first().name == QLatin1String("Firefox"));
    // Seçilen uygulama kaldırıldıysa seçim yok sayılır
    CHECK(setDefaultOpener(*categoryOf(pdf), QStringLiteral("yok.desktop")));
    CHECK(!hasChosenOpener(pdf) && openers(pdf).first().name == QLatin1String("Papers"));
    CHECK(categoryOf(QStringLiteral("/yok/a.heic"))->id == QLatin1String("image"));
    CHECK(categoryOf(QStringLiteral("/yok/a.docx"))->id == QLatin1String("document"));
    CHECK(categoryOf(QStringLiteral("/yok/a.bilinmez")) == nullptr);

    const QStringList types = {QStringLiteral("a/b")};
    const QString app = QStringLiteral("x.desktop");
    CHECK(withDefaultApp("", types, app) == "[Default Applications]\na/b=x.desktop\n");
    CHECK(withDefaultApp("[Default Applications]\na/b=y.desktop\nc/d=z.desktop\n\n"
                         "[Added Associations]\na/b=q.desktop;\n",
                         types, app) == "[Default Applications]\na/b=x.desktop\nc/d=z.desktop\n\n"
                                        "[Added Associations]\na/b=q.desktop;\n");
    CHECK(withDefaultApp("[Added Associations]\na/b=q.desktop;", types, app) ==
          "[Added Associations]\na/b=q.desktop;\n[Default Applications]\na/b=x.desktop\n");
    CHECK(openCommand(root + QStringLiteral("/a.deb")).value(0) ==
          QLatin1String("ankaros-packages"));

    if (failures == 0)
        std::puts("filetypes_test: tamam");
    return failures == 0 ? 0 : 1;
}
