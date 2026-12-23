// Dosya işlemleri (fileoperations.h). Geçici bir ev klasöründe çalışır.
#include "fileoperations.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <cstdio>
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

int main()
{
    using namespace fileoperations;
    const QTemporaryDir temporary;
    const QString home = QFileInfo(temporary.path()).canonicalFilePath();
    qputenv("HOME", home.toLocal8Bit());
    qunsetenv("XDG_DATA_HOME");
    QDir folder(home);

    // Adlar
    CHECK(nameError(QStringLiteral("rapor.pdf")).isEmpty());
    CHECK(!nameError(QStringLiteral("  ")).isEmpty());
    CHECK(!nameError(QStringLiteral("a/b")).isEmpty());
    CHECK(!nameError(QStringLiteral("..")).isEmpty());
    CHECK(!nameError(QString(200, u'ş')).isEmpty());
    write(home + QStringLiteral("/a.tar.gz"), "1");
    write(home + QStringLiteral("/.gizli"), "1");
    folder.mkdir(QStringLiteral("v1.2"));
    CHECK(freeName(home, QStringLiteral("yok.txt")) == QLatin1String("yok.txt"));
    CHECK(freeName(home, QStringLiteral("a.tar.gz")) == QLatin1String("a 2.tar.gz"));
    CHECK(freeName(home, QStringLiteral(".gizli")) == QLatin1String(".gizli 2"));
    CHECK(freeName(home, QStringLiteral("v1.2")) == QLatin1String("v1.2 2"));

    // Kopyalama: alt klasörler, izinler, zaman, bağlantılar
    const QString source = home + QStringLiteral("/Kaynak");
    folder.mkpath(QStringLiteral("Kaynak/alt"));
    write(source + QStringLiteral("/alt/ş.txt"), QByteArray(3 * 1024 * 1024, 'x'));
    QFile::setPermissions(source + QStringLiteral("/alt/ş.txt"),
                          QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    CHECK(symlink("/yok/boyle/yer",
                  QFile::encodeName(source + QStringLiteral("/bag")).constData()) == 0);
    CHECK(totalSize({source}) == 3 * 1024 * 1024);
    qint64 advanced = 0;
    Context context;
    context.advanced = [&](qint64 bytes) { advanced += bytes; };
    const QString target = home + QStringLiteral("/Hedef");
    CHECK(copy(source, target, context).isEmpty());
    CHECK(advanced == 3 * 1024 * 1024);
    CHECK(read(target + QStringLiteral("/alt/ş.txt")).size() == 3 * 1024 * 1024);
    CHECK(QFileInfo(target + QStringLiteral("/alt/ş.txt")).permission(QFile::ExeOwner));
    CHECK(QFileInfo(target + QStringLiteral("/alt/ş.txt")).lastModified() ==
          QFileInfo(source + QStringLiteral("/alt/ş.txt")).lastModified());
    CHECK(exists(target + QStringLiteral("/bag")) &&
          QFileInfo(target + QStringLiteral("/bag")).isSymLink());
    // Var olanın üstüne yazmaz, kendi içine kopyalamaz ve taşımaz, geride yarım dosya bırakmaz
    CHECK(!copy(source, target).isEmpty());
    CHECK(!copy(source, source + QStringLiteral("/alt/yeni")).isEmpty());
    CHECK(!move(source, source + QStringLiteral("/alt/yeni")).isEmpty());
    CHECK(folder.entryList({QStringLiteral(".ankaros-*")}, QDir::AllEntries | QDir::Hidden)
              .isEmpty());
    // Durdurulan kopya
    std::atomic<bool> cancelled = true;
    Context stopped;
    stopped.cancelled = &cancelled;
    CHECK(!copy(source, home + QStringLiteral("/Yarim"), stopped).isEmpty());
    CHECK(!exists(home + QStringLiteral("/Yarim")));
    CHECK(folder.entryList({QStringLiteral(".ankaros-*")}, QDir::AllEntries | QDir::Hidden)
              .isEmpty());

    // Taşıma
    write(home + QStringLiteral("/bir"), "1");
    write(home + QStringLiteral("/iki"), "2");
    CHECK(!move(home + QStringLiteral("/bir"), home + QStringLiteral("/iki")).isEmpty());
    CHECK(read(home + QStringLiteral("/iki")) == "2");
    CHECK(move(home + QStringLiteral("/bir"), target + QStringLiteral("/bir")).isEmpty());
    CHECK(!exists(home + QStringLiteral("/bir")) && read(target + QStringLiteral("/bir")) == "1");

    // Silme sembolik bağlantının gösterdiği klasöre dokunmaz
    const QString link = home + QStringLiteral("/baglanti");
    CHECK(QFile::link(target, link));
    CHECK(remove(link).isEmpty());
    CHECK(!exists(link) && exists(target + QStringLiteral("/bir")));
    folder.mkdir(QStringLiteral("Dis"));
    CHECK(QFile::link(target, home + QStringLiteral("/Dis/baglanti")));
    CHECK(remove(home + QStringLiteral("/Dis")).isEmpty());
    CHECK(!exists(home + QStringLiteral("/Dis")) && exists(target + QStringLiteral("/bir")));

    // Çöp kutusu
    const QString file = home + QStringLiteral("/yüzde %20.txt");
    write(file, "ilk");
    CHECK(moveToTrash(file).isEmpty());
    write(file, "ikinci");
    CHECK(moveToTrash(file).isEmpty());
    CHECK(!exists(file));
    CHECK(trashEntries().size() == 2);
    CHECK(trashEntries().first().original == file && trashEntries().first().deleted.isValid());
    CHECK(!moveToTrash(home).isEmpty());
    CHECK(!moveToTrash(file).isEmpty());
    QString restored;
    CHECK(restore(trashFolder() + QStringLiteral("/yüzde %20.txt"), &restored).isEmpty());
    CHECK(restored == file && read(file) == "ilk");
    // Eski yerinde aynı adlı bir dosya varsa üstüne yazmaz
    CHECK(restore(trashFolder() + QStringLiteral("/yüzde %20 2.txt"), &restored).isEmpty());
    CHECK(read(file) == "ilk" && read(restored) == "ikinci");
    CHECK(trashEntries().isEmpty());
    CHECK(moveToTrash(target).isEmpty());
    CHECK(removeFromTrash(trashFolder() + QStringLiteral("/Hedef")).isEmpty());
    CHECK(QDir(trashFolder() + QStringLiteral("/../info")).isEmpty());

    if (failures == 0)
        std::puts("fileoperations_test: tamam");
    return failures == 0 ? 0 : 1;
}
