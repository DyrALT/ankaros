// .rpm başlığının okunması (rpmpackage.h)
#include "rpmpackage.h"

#include <QBuffer>
#include <QList>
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

struct Entry
{
    quint32 tag;
    quint32 type;
    QByteArray data;
};

static QByteArray be32(quint32 value)
{
    QByteArray bytes(4, '\0');
    qToBigEndian(value, bytes.data());
    return bytes;
}

static QByteArray be64(quint64 value)
{
    QByteArray bytes(8, '\0');
    qToBigEndian(value, bytes.data());
    return bytes;
}

static Entry string(quint32 tag, const QByteArray &value, quint32 type = 6)
{
    return {tag, type, value + '\0'};
}

static QByteArray intro(quint32 entries, quint32 store)
{
    return QByteArray("\x8e\xad\xe8\x01", 4) + be32(0) + be32(entries) + be32(store);
}

static QByteArray header(const QList<Entry> &entries)
{
    QByteArray index;
    QByteArray store;
    for (const Entry &entry : entries) {
        index += be32(entry.tag) + be32(entry.type) + be32(quint32(store.size())) + be32(1);
        store += entry.data;
    }
    return intro(quint32(entries.size()), quint32(store.size())) + index + store;
}

static QByteArray lead()
{
    return QByteArray("\xed\xab\xee\xdb", 4) + QByteArray(92, '\0');
}

// İmza başlığı 8 bayta tamamlanır
static QByteArray start(const QByteArray &signature = "imza!")
{
    QByteArray bytes = lead() + header({{1000, 7, signature}});
    return bytes + QByteArray((8 - bytes.size() % 8) % 8, '\0');
}

static RpmPackage::Info read(QByteArray bytes)
{
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    return RpmPackage::read(buffer);
}

static void readsPackages()
{
    const QList<Entry> entries = {
        string(1000, "code"),    string(1001, "1.151.1"),          string(1002, "1797642995.el8"),
        {1009, 4, be32(907264)}, string(1011, "Microsoft\n Corp"), string(1015, "Paketleyen"),
        string(1022, "aarch64")};
    // Her hizalama
    for (int length = 0; length < 9; ++length) {
        const RpmPackage::Info info =
            read(start(QByteArray(length, 'x')) + header(entries) + "veri");
        CHECK(info.name == "code");
        CHECK(info.version == "1.151.1");
        CHECK(info.release == "1797642995.el8");
        CHECK(info.vendor == "Microsoft Corp");
        CHECK(info.architecture == "aarch64");
        CHECK(info.size == 907264);
    }

    // Uzun boyut öncelikli, yayıncı yoksa paketleyen, i18n metin de okunur
    const RpmPackage::Info big = read(start() + header({string(1000, "buyuk", 9),
                                                        {5009, 5, be64(6000000000ull)},
                                                        {1009, 4, be32(5)},
                                                        string(1015, "Biri <a@b.c>")}));
    CHECK(big.name == "buyuk");
    CHECK(big.size == 6000000000ll);
    CHECK(big.vendor == "Biri <a@b.c>");
}

static void rejectsBrokenFiles()
{
    const QByteArray good = start() + header({string(1000, "x"), string(1001, "1")});
    CHECK(read(good).name == "x");
    // Her uzunlukta kesilmiş dosya
    for (qsizetype length = 0; length < good.size(); ++length)
        CHECK(read(good.left(length)).name.isEmpty());
    CHECK(read("!<arch>\n" + QByteArray(500, 'x')).name.isEmpty());
    CHECK(read(lead() + QByteArray(500, '\0')).name.isEmpty());

    // Aşırı sayı ve boyutlar, imzada ve ana başlıkta
    for (const QByteArray &bad : {intro(0xffffffff, 0), intro(0, 0xffffffff),
                                  intro(0xffffffff, 0xffffffff), intro(4096, 32 * 1024 * 1024)}) {
        CHECK(read(lead() + bad + QByteArray(64, '\0')).name.isEmpty());
        CHECK(read(start() + bad + QByteArray(64, '\0')).name.isEmpty());
    }

    // Veri dışını gösteren girdi ve sonlanmayan metin
    const QByteArray store = "ad";
    CHECK(read(start() + intro(1, 2) + be32(1000) + be32(6) + be32(0xfffffff0) + be32(1) + store)
              .name.isEmpty());
    CHECK(read(start() + intro(1, 2) + be32(1000) + be32(6) + be32(0) + be32(1) + store)
              .name.isEmpty());
    // Yanlış tür, çok uzun metin
    CHECK(read(start() + header({string(1000, "x", 4)})).name.isEmpty());
    CHECK(read(start() + header({string(1000, QByteArray(2000, 'a'))})).name.isEmpty());

    // Verinin sonuna taşan ya da negatife dönen boyut yok sayılır
    CHECK(read(start() + header({string(1000, "x"), {1009, 4, "ab"}})).size == 0);
    CHECK(read(start() + header({string(1000, "x"), {5009, 5, "abcd"}})).size == 0);
    CHECK(read(start() + header({string(1000, "x"), {5009, 5, be64(~0ull)}})).size == 0);
}

int main()
{
    readsPackages();
    rejectsBrokenFiles();
    if (failures == 0)
        std::puts("rpmpackage_test: bütün testler geçti");
    return failures == 0 ? 0 : 1;
}
