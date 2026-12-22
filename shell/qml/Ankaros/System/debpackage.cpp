#include "debpackage.h"

namespace DebPackage {

namespace {
constexpr qint64 maxMember = 4 * 1024 * 1024;
constexpr qsizetype arHeader = 60;
constexpr qsizetype tarBlock = 512;
} // namespace

Member controlMember(QIODevice &file)
{
    if (file.read(8) != "!<arch>\n")
        return {};
    // control.tar ilk üç üyeden biridir: debian-binary, (isteğe bağlı imza), control.tar
    for (int i = 0; i < 4; ++i) {
        const QByteArray header = file.read(arHeader);
        if (header.size() != arHeader || !header.endsWith("`\n"))
            return {};
        QByteArray name = header.left(16).trimmed();
        if (name.endsWith('/'))
            name.chop(1);
        bool ok = false;
        const qint64 size = header.mid(48, 10).trimmed().toLongLong(&ok);
        if (!ok || size < 0)
            return {};
        if (name.startsWith("control.tar")) {
            if (size > maxMember)
                return {};
            const QByteArray data = file.read(size);
            return data.size() == size ? Member{name, data} : Member{};
        }
        // Üyeler çift sayıya tamamlanır
        if (size > file.size() || !file.seek(file.pos() + size + size % 2))
            return {};
    }
    return {};
}

QByteArray controlText(const QByteArray &tar)
{
    for (qsizetype offset = 0; offset + tarBlock <= tar.size();) {
        QByteArray name = tar.mid(offset, 100);
        name.truncate(
            qMax<qsizetype>(0, name.indexOf('\0') < 0 ? name.size() : name.indexOf('\0')));
        if (name.isEmpty())
            return {};
        QByteArray sizeField = tar.mid(offset + 124, 12);
        sizeField.replace('\0', ' ');
        bool ok = false;
        const qint64 size = sizeField.trimmed().toLongLong(&ok, 8);
        if (!ok || size < 0 || size > tar.size() - offset - tarBlock)
            return {};
        if (name == "./control" || name == "control")
            return tar.mid(offset + tarBlock, size);
        offset += tarBlock + (size + tarBlock - 1) / tarBlock * tarBlock;
    }
    return {};
}

QHash<QString, QString> parseControl(const QByteArray &text)
{
    QHash<QString, QString> fields;
    for (const QByteArray &line : text.split('\n')) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0 && line[0] != ' ' && line[0] != '\t')
            fields.insert(QString::fromUtf8(line.left(colon)),
                          QString::fromUtf8(line.mid(colon + 1)).simplified());
    }
    return fields;
}

} // namespace DebPackage
