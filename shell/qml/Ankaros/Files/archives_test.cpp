// Arşivler (archives.h). Kötü niyetli arşivler libarchive ile burada oluşturulur.
#include "archives.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <archive.h>
#include <archive_entry.h>
#include <atomic>
#include <clocale>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(e)                                                                                   \
    do {                                                                                           \
        if (!(e)) {                                                                                \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s:%d: başarısız: %s\n", __FILE__, __LINE__, #e);                \
        }                                                                                          \
    } while (false)

static void write(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        ++failures;
    file.write(data);
}

static QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

struct Item
{
    const char *name;
    const char *data;
    const char *link = nullptr;
};

// Şifreli zip'te geleneksel ZipCrypto: her zip programı açar, OpenSSL gerekmez
static void pack(const QString &path, const QList<Item> &items, const char *password = nullptr)
{
    archive *handle = archive_write_new();
    if (path.endsWith(QLatin1String(".zip"))) {
        archive_write_set_format_zip(handle);
        if (password) {
            archive_write_set_options(handle, "zip:encryption=traditional");
            archive_write_set_passphrase(handle, password);
        }
    } else {
        archive_write_set_format_pax_restricted(handle);
        archive_write_add_filter_gzip(handle);
    }
    CHECK(archive_write_open_filename(handle, QFile::encodeName(path).constData()) == ARCHIVE_OK);
    for (const Item &item : items) {
        archive_entry *entry = archive_entry_new();
        archive_entry_set_pathname(entry, item.name);
        archive_entry_set_perm(entry, 04755);
        archive_entry_set_filetype(entry, item.link ? AE_IFLNK : AE_IFREG);
        if (item.link)
            archive_entry_set_symlink(entry, item.link);
        archive_entry_set_size(entry, item.link ? 0 : la_int64_t(qstrlen(item.data)));
        CHECK(archive_write_header(handle, entry) >= ARCHIVE_WARN);
        if (!item.link)
            archive_write_data(handle, item.data, qstrlen(item.data));
        archive_entry_free(entry);
    }
    CHECK(archive_write_close(handle) == ARCHIVE_OK);
    archive_write_free(handle);
}

static QStringList names(const QString &folder)
{
    return QDir(folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::System |
                                  QDir::NoDotAndDotDot);
}

int main()
{
    using namespace archives;
    // Uygulamalarda bunu QCoreApplication yapar
    if (!std::setlocale(LC_CTYPE, "C.UTF-8"))
        std::setlocale(LC_CTYPE, "en_US.UTF-8");
    const QTemporaryDir temporary;
    const QString root = temporary.path();
    QDir(root).mkpath(QStringLiteral("kaynak/Çalışma/boş"));
    QDir(root).mkpath(QStringLiteral("hedef"));
    const QString source = root + QStringLiteral("/kaynak");
    const QString target = root + QStringLiteral("/hedef");
    write(source + QStringLiteral("/Çalışma/ığüşöçİ.txt"), "merhaba");
    write(source + QStringLiteral("/tek.txt"), "tek");

    CHECK(isArchive(QFileInfo(QStringLiteral("/yok/a.ZIP"))));
    CHECK(isArchive(QFileInfo(QStringLiteral("/yok/a.tar.gz"))));
    CHECK(!isArchive(QFileInfo(QStringLiteral("/yok/a.docx"))));

    // Klasör: aynı adla geri gelir, Türkçe adlar ve boş klasörler korunur
    Result zip = compress({source + QStringLiteral("/Çalışma")}, root);
    CHECK(zip.error.isEmpty() && zip.path == root + QStringLiteral("/Çalışma.zip"));
    Result out = extract(zip.path, target);
    CHECK(out.error.isEmpty() && out.path == target + QStringLiteral("/Çalışma"));
    CHECK(read(out.path + QStringLiteral("/ığüşöçİ.txt")) == "merhaba");
    CHECK(QFileInfo(out.path + QStringLiteral("/boş")).isDir());
    // İkinci kez: eskisinin üstüne yazılmaz
    CHECK(extract(zip.path, target).path == target + QStringLiteral("/Çalışma 2"));

    // Birden çok öğe: arşivin adıyla bir klasöre çıkar
    zip =
        compress({source + QStringLiteral("/Çalışma"), source + QStringLiteral("/tek.txt")}, root);
    CHECK(zip.path == root + QStringLiteral("/Arşiv.zip"));
    out = extract(zip.path, target);
    CHECK(out.path == target + QStringLiteral("/Arşiv"));
    CHECK(read(out.path + QStringLiteral("/tek.txt")) == "tek");
    CHECK(compress({source + QStringLiteral("/tek.txt")}, root).path ==
          root + QStringLiteral("/tek.zip"));

    // Klasörün dışına yazmaya çalışan arşivler
    pack(root + QStringLiteral("/kotu.zip"), {{"../kacti.txt", "x"}, {"iyi.txt", "y"}});
    CHECK(extract(root + QStringLiteral("/kotu.zip"), target).path ==
          target + QStringLiteral("/iyi.txt"));
    CHECK(!QFile::exists(root + QStringLiteral("/kacti.txt")));
    const QByteArray outside = QFile::encodeName(source);
    pack(root + QStringLiteral("/bag.tar.gz"),
         {{"d", "", outside.constData()}, {"d/kacti.txt", "x"}, {"b.txt", "y"}});
    extract(root + QStringLiteral("/bag.tar.gz"), target);
    CHECK(!QFile::exists(source + QStringLiteral("/kacti.txt")));
    pack(root + QStringLiteral("/mutlak.tar.gz"), {{"/tmp/a.txt", "x"}});
    CHECK(extract(root + QStringLiteral("/mutlak.tar.gz"), target).path ==
          target + QStringLiteral("/tmp"));
    // setuid biti alınmaz
    pack(root + QStringLiteral("/izin.tar.gz"), {{"program", "x"}});
    const QFileInfo program(extract(root + QStringLiteral("/izin.tar.gz"), target).path);
    struct stat info = {};
    CHECK(stat(QFile::encodeName(program.filePath()).constData(), &info) == 0 &&
          (info.st_mode & 07000) == 0);

    // Şifre
    const QString secret = root + QStringLiteral("/gizli.zip");
    pack(secret, {{"gizli.txt", "sır"}}, "doğru");
    CHECK(extract(secret, target).locked);
    CHECK(extract(secret, target, QStringLiteral("yanlış")).locked);
    out = extract(secret, target, QStringLiteral("doğru"));
    CHECK(out.error.isEmpty() && read(out.path) == QByteArray("sır"));

    // Bozuk arşiv, iptal: geriye bir şey kalmaz
    const QStringList before = names(target);
    write(root + QStringLiteral("/bozuk.zip"), "zip değil");
    out = extract(root + QStringLiteral("/bozuk.zip"), target);
    CHECK(!out.error.isEmpty() && !out.locked);
    const std::atomic<bool> cancelled = true;
    fileoperations::Context context;
    context.cancelled = &cancelled;
    CHECK(!extract(zip.path, target, {}, context).error.isEmpty());
    CHECK(!compress({source}, target, context).error.isEmpty());
    CHECK(names(target) == before);

    CHECK(decodeName("d\x81z\x87"
                     "e \x9e\x98\x8d") == QStringLiteral("düzçe Şİı"));
    CHECK(decodeName("düz") == QStringLiteral("düz"));

    if (failures == 0)
        std::puts("archives_test: tamam");
    return failures == 0 ? 0 : 1;
}
