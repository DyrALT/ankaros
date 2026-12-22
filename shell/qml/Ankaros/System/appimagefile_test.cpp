// AppImage başlığının ve dosya adının okunması (appimagefile.h)
#include "appimagefile.h"

#include <QBuffer>
#include <QtEndian>

#include <cstdio>

static int failures = 0;
#define CHECK(e)                                                                                   \
    do {                                                                                           \
        if (!(e)) {                                                                                \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s:%d: başarısız: %s\n", __FILE__, __LINE__, #e);                \
        }                                                                                          \
    } while (false)

static QByteArray header(char type, quint16 machine)
{
    QByteArray bytes(64, '\0');
    bytes.replace(0, 7,
                  QByteArray("\x7f"
                             "ELF\x02\x01\x01",
                             7));
    bytes.replace(8, 2, "AI");
    bytes[10] = type;
    qToLittleEndian(machine, bytes.data() + 18);
    return bytes;
}

static QByteArray changed(int offset, char value)
{
    QByteArray bytes = header(2, 183);
    bytes[offset] = value;
    return bytes;
}

static AppImageFile::Info read(QByteArray bytes)
{
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    return AppImageFile::read(buffer);
}

static void readsHeaders()
{
    CHECK(read(header(2, 183)).type == 2);
    CHECK(read(header(2, 183)).architecture == QLatin1String("aarch64"));
    CHECK(read(header(2, 62) + QByteArray(1000, 'x')).architecture == QLatin1String("x86_64"));
    CHECK(read(header(1, 62)).type == 1);
    // Tanınmayan işlemci
    CHECK(read(header(2, 40)).type == 2);
    CHECK(read(header(2, 40)).architecture.isEmpty());
}

static void rejectsBrokenFiles()
{
    CHECK(read({}).type == 0);
    CHECK(read("bozuk").type == 0);
    CHECK(read(QByteArray(64, '\0')).type == 0);
    for (int size = 0; size < 64; ++size)
        CHECK(read(header(2, 183).left(size)).type == 0);
    CHECK(read(changed(0, 'x')).type == 0);
    CHECK(read(changed(4, 1)).type == 0); // 32 bit
    CHECK(read(changed(5, 2)).type == 0); // big-endian
    CHECK(read(changed(8, '\0')).type == 0);
    CHECK(read(changed(9, 'X')).type == 0);
    CHECK(read(header(0, 183)).type == 0);
    CHECK(read(header(3, 183)).type == 0);
    CHECK(read(header(char(0xff), 183)).type == 0);
}

static bool title(const char *fileName, const char *name, const char *version)
{
    const AppImageFile::Title result = AppImageFile::parseFileName(QString::fromUtf8(fileName));
    return result.name == QString::fromUtf8(name) && result.version == QString::fromUtf8(version);
}

static void parsesFileNames()
{
    CHECK(title("Obsidian-1.9.2-arm64.AppImage", "Obsidian", "1.9.2"));
    CHECK(title("krita-5.2.2-x86_64.appimage", "krita", "5.2.2"));
    CHECK(title("LibreOffice-24.8.4.2.basic-x86_64.AppImage", "LibreOffice", "24.8.4.2"));
    CHECK(title("my-app_v2.0rc1_linux_aarch64.AppImage", "my-app", "2.0rc1"));
    CHECK(title("nvim-linux-arm64.appimage", "nvim", ""));
    CHECK(title("App 7.APPIMAGE", "App", "7"));
    CHECK(title("Kalem.AppImage", "Kalem", ""));
    CHECK(title("linuxqq-3.1.AppImage", "linuxqq", "3.1"));
    // Rakamla başlayan ad sürüm sayılmaz
    CHECK(title("7zip.AppImage", "7zip", ""));
    CHECK(title("1.2.3.AppImage", "1.2.3", ""));
    CHECK(title(".AppImage", "", ""));
}

int main()
{
    readsHeaders();
    rejectsBrokenFiles();
    parsesFileNames();
    if (failures == 0)
        std::puts("appimagefile_test: bütün testler geçti");
    return failures == 0 ? 0 : 1;
}
