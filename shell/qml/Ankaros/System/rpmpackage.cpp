#include "rpmpackage.h"

#include <QByteArray>
#include <QtEndian>

#include <limits>

namespace RpmPackage {

namespace {

constexpr qint64 leadSize = 96;
constexpr qint64 introSize = 16;
constexpr qint64 entrySize = 16;
// rpm'in kendi sınırlarından küçük, gerçek paketlerin başlıklarından büyük
constexpr quint32 maxEntries = 4096;
constexpr quint32 maxStore = 32 * 1024 * 1024;
constexpr qsizetype maxText = 1024;

enum Tag : quint32
{
    Name = 1000,
    Version = 1001,
    Release = 1002,
    Size = 1009,
    Vendor = 1011,
    Packager = 1015,
    Architecture = 1022,
    LongSize = 5009,
};

enum Type : quint32
{
    Int32 = 4,
    Int64 = 5,
    String = 6,
    StringArray = 8,
    I18nString = 9,
};

quint32 number(const QByteArray &data, qsizetype offset)
{
    return qFromBigEndian<quint32>(data.constData() + offset);
}

// Başlığın girişi: sihirli sayı, ayrılmış alan, girdi sayısı ve veri boyutu
bool readIntro(QIODevice &file, quint32 &entries, quint32 &store)
{
    const QByteArray intro = file.read(introSize);
    if (intro.size() != introSize || !intro.startsWith("\x8e\xad\xe8\x01"))
        return false;
    entries = number(intro, 8);
    store = number(intro, 12);
    return entries <= maxEntries && store <= maxStore;
}

QString text(const QByteArray &store, quint32 type, quint32 offset)
{
    if (type != String && type != StringArray && type != I18nString)
        return {};
    const qsizetype end = store.indexOf('\0', offset);
    if (end < 0 || end - qsizetype(offset) > maxText)
        return {};
    return QString::fromUtf8(store.mid(offset, end - offset)).simplified();
}

} // namespace

Info read(QIODevice &file)
{
    const QByteArray lead = file.read(leadSize);
    if (lead.size() != leadSize || !lead.startsWith("\xed\xab\xee\xdb"))
        return {};

    // İmza başlığı atlanır, sonu 8 bayta tamamlanır
    quint32 entries = 0;
    quint32 storeSize = 0;
    if (!readIntro(file, entries, storeSize))
        return {};
    const qint64 signature = introSize + entries * entrySize + storeSize;
    const qint64 header = leadSize + (signature + 7) / 8 * 8;
    if (header > file.size() || !file.seek(header) || !readIntro(file, entries, storeSize))
        return {};

    const qint64 indexSize = entries * entrySize;
    if (indexSize + storeSize > file.size() - file.pos())
        return {};
    const QByteArray index = file.read(indexSize);
    const QByteArray store = file.read(storeSize);
    if (index.size() != indexSize || store.size() != qsizetype(storeSize))
        return {};

    Info info;
    QString packager;
    qint64 longSize = -1;
    for (qsizetype at = 0; at < index.size(); at += entrySize) {
        const quint32 tag = number(index, at);
        const quint32 type = number(index, at + 4);
        const quint32 offset = number(index, at + 8);
        if (offset >= storeSize)
            continue;
        switch (tag) {
        case Name:
            info.name = text(store, type, offset);
            break;
        case Version:
            info.version = text(store, type, offset);
            break;
        case Release:
            info.release = text(store, type, offset);
            break;
        case Vendor:
            info.vendor = text(store, type, offset);
            break;
        case Packager:
            packager = text(store, type, offset);
            break;
        case Architecture:
            info.architecture = text(store, type, offset);
            break;
        case Size:
            if (type == Int32 && storeSize - offset >= 4)
                info.size = number(store, offset);
            break;
        case LongSize:
            if (type == Int64 && storeSize - offset >= 8) {
                const quint64 value = qFromBigEndian<quint64>(store.constData() + offset);
                if (value <= quint64(std::numeric_limits<qint64>::max()))
                    longSize = qint64(value);
            }
            break;
        default:
            break;
        }
    }
    if (info.name.isEmpty())
        return {};
    if (info.vendor.isEmpty())
        info.vendor = packager;
    if (longSize >= 0)
        info.size = longSize;
    return info;
}

} // namespace RpmPackage
