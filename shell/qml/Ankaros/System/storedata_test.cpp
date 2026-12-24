// Mağaza verisi (storedata.cpp): katalog dosyası ve apt çıktıları
#include "storedata.h"

#include <QFile>
#include <QSet>

#include <cstdio>

static int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
            ++failures;                                                                            \
        }                                                                                          \
    } while (false)

static QString text(const QVariant &app, const char *key)
{
    return app.toMap().value(QLatin1String(key)).toString();
}

static void readsCatalog(const char *path)
{
    QFile file(QString::fromLocal8Bit(path));
    CHECK(file.open(QIODevice::ReadOnly));
    const QString content = QString::fromUtf8(file.readAll());
    const QVariantList apps = StoreData::parseCatalog(content);
    // Hiçbir satır atlanmamalı, kimlikler tekrarlanmamalı
    qsizetype rows = 0;
    for (const QString &line : content.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
        rows += line.startsWith(QLatin1Char('#')) ? 0 : 1;
    CHECK(rows > 0 && apps.size() == rows);
    QSet<QString> ids;
    for (const QVariant &app : apps) {
        ids.insert(text(app, "id"));
        CHECK(app.toMap().value(QStringLiteral("download")).toInt() > 0);
        CHECK(app.toMap().value(QStringLiteral("disk")).toInt() > 0);
        CHECK(!text(app, "description").isEmpty());
        CHECK(QFile::exists(QString::fromLocal8Bit(path).section(QLatin1Char('/'), 0, -2) +
                            QStringLiteral("/magaza/") + text(app, "id") + QStringLiteral(".png")));
    }
    CHECK(ids.size() == rows);

    // Ortak kütüphaneler bir kez sayılır, liste boşsa indirilecek bir şey yoktur
    const QVariantList two = {QVariantMap{{QStringLiteral("download"), 106}},
                              QVariantMap{{QStringLiteral("download"), 45}}};
    CHECK(StoreData::downloadSize(two, false) == 33 + 73 + 12);
    CHECK(StoreData::downloadSize(two, true) == 110 + 33 + 73 + 12);
    CHECK(StoreData::downloadSize({}, true) == 0);
}

static void searches()
{
    const QString output = QStringLiteral("libgnote - note library\n"
                                          "gnote - note-taking program\n"
                                          "xournalpp - handwriting Notetaking software\n"
                                          "zim - desktop wiki with note support\n"
                                          "notes - small app\n"
                                          "notes-data - small app data\n"
                                          "gimp - image editor\n");
    const QVariantList found = StoreData::parseSearch(output, QStringLiteral("Note"), 10);
    CHECK(found.size() == 3);
    CHECK(text(found.value(0), "name") == QLatin1String("notes"));
    CHECK(text(found.value(1), "name") == QLatin1String("gnote"));
    CHECK(text(found.value(2), "kind") == QLatin1String("desktop wiki with note support"));
    CHECK(StoreData::parseSearch(output, QStringLiteral("note"), 1).size() == 1);
    CHECK(StoreData::parseSearch(output, QStringLiteral("note wiki"), 9).size() == 1);
    CHECK(StoreData::parseSearch(output, QStringLiteral("  "), 9).isEmpty());
    // Türkçe klavyeyle büyük yazılınca da (ortak arama kuralı)
    CHECK(StoreData::parseSearch(output, QStringLiteral("WİKI"), 9).size() == 1);
    CHECK(StoreData::searchPattern(QStringLiteral("c++")) == QLatin1String("c\\+\\+"));
}

static void readsDetails()
{
    const QVariantMap details = StoreData::parseDetails(
        QStringLiteral("Package: gnote\nVersion: 48.0-1\nDescription-en: note-taking\n"
                       " Gnote is a desktop\n note application.\n .\n Features: x\n"
                       "Description-md5: 0\n"
                       "Need to get 512 kB/12.6 MB of archives.\n"
                       "After this operation, 1,234 MB of additional disk space will be used.\n"));
    CHECK(details.value(QStringLiteral("version")) == QStringLiteral("48.0-1"));
    CHECK(details.value(QStringLiteral("description")) ==
          QStringLiteral("Gnote is a desktop note application."));
    CHECK(details.value(QStringLiteral("download")).toInt() == 13);
    CHECK(details.value(QStringLiteral("disk")).toInt() == 1234);
}

int main(int argc, char *argv[])
{
    CHECK(argc == 2);
    if (argc == 2)
        readsCatalog(argv[1]);
    searches();
    readsDetails();
    return failures == 0 ? 0 : 1;
}
