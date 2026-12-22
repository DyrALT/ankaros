#include "appimagefile.h"

#include <QByteArray>
#include <QRegularExpression>
#include <QtEndian>

namespace AppImageFile {

namespace {

constexpr qint64 headerSize = 64;
constexpr quint16 machineX86 = 62;
constexpr quint16 machineArm = 183;

} // namespace

Info read(QIODevice &file)
{
    const QByteArray header = file.read(headerSize);
    // 64 bit (2), little-endian (1). AppImage işareti ELF'in kullanılmayan baytlarındadır.
    if (header.size() != headerSize ||
        !header.startsWith("\x7f"
                           "ELF\x02\x01") ||
        header.mid(8, 2) != "AI")
        return {};
    const int type = header.at(10);
    if (type != 1 && type != 2)
        return {};

    Info info;
    info.type = type;
    const quint16 machine = qFromLittleEndian<quint16>(header.constData() + 18);
    if (machine == machineArm)
        info.architecture = QStringLiteral("aarch64");
    else if (machine == machineX86)
        info.architecture = QStringLiteral("x86_64");
    return info;
}

Title parseFileName(const QString &fileName)
{
    static const QRegularExpression suffix(QStringLiteral("\\.appimage$"),
                                           QRegularExpression::CaseInsensitiveOption);
    // İşlemci ve sistem ekleri, yalnızca tam sözcük olarak ve başta değilken
    static const QRegularExpression platform(
        QStringLiteral("[-_. ](x86[-_]64|amd64|x64|aarch64|arm64|armv7l|armhf|i[36]86|ia32|linux)"
                       "(?=[-_. ]|$)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression versioned(
        QStringLiteral("^(.+?)[-_ ]v?(\\d+(?:\\.\\d+)*(?:[a-z]+\\d*)?)(?:[-_ .+].*)?$"),
        QRegularExpression::CaseInsensitiveOption);

    QString base = fileName.simplified();
    base.remove(suffix);
    base.remove(platform);
    const QRegularExpressionMatch match = versioned.match(base);
    if (match.hasMatch())
        return {match.captured(1), match.captured(2)};
    return {base, {}};
}

} // namespace AppImageFile
