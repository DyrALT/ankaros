#include "filetypes.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeDatabase>
#include <QMimeType>
#include <QProcess>

#include <cmath>

namespace filetypes {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("FileTypes", text);
}

QString suffixOf(const QFileInfo &file)
{
    return file.suffix().toLower();
}

bool isPackage(const QString &suffix)
{
    return suffix == QLatin1String("deb") || suffix == QLatin1String("rpm") ||
           suffix == QLatin1String("appimage") || suffix == QLatin1String("exe") ||
           suffix == QLatin1String("msi");
}

bool isWindowsProgram(const QString &suffix)
{
    return suffix == QLatin1String("exe") || suffix == QLatin1String("msi");
}

QString kindOf(const QFileInfo &file)
{
    if (file.isDir())
        return QStringLiteral("folder");
    const QString suffix = suffixOf(file);
    if (isPackage(suffix))
        return QStringLiteral("package");
    // Uzantıdan: listelerken dosyaların içi okunmaz
    static const QMimeDatabase database;
    const QMimeType type = database.mimeTypeForFile(file, QMimeDatabase::MatchExtension);
    const QString name = type.name();
    if (name == QLatin1String("application/pdf"))
        return QStringLiteral("pdf");
    for (const auto &[prefix, icon] : {std::pair{"image/", "image"}, std::pair{"audio/", "audio"},
                                       std::pair{"video/", "video"}}) {
        if (name.startsWith(QLatin1String(prefix)))
            return QString::fromLatin1(icon);
    }
    static const QStringList archives = {
        QStringLiteral("zip"), QStringLiteral("7z"),  QStringLiteral("rar"), QStringLiteral("gz"),
        QStringLiteral("xz"),  QStringLiteral("bz2"), QStringLiteral("zst"), QStringLiteral("tar"),
        QStringLiteral("tgz"), QStringLiteral("txz"), QStringLiteral("iso")};
    if (archives.contains(suffix))
        return QStringLiteral("archive");
    static const QStringList documents = {
        QStringLiteral("txt"),  QStringLiteral("md"),  QStringLiteral("log"),
        QStringLiteral("csv"),  QStringLiteral("rtf"), QStringLiteral("doc"),
        QStringLiteral("docx"), QStringLiteral("odt"), QStringLiteral("xls"),
        QStringLiteral("xlsx"), QStringLiteral("ods"), QStringLiteral("ppt"),
        QStringLiteral("pptx"), QStringLiteral("odp"), QStringLiteral("epub")};
    if (documents.contains(suffix) || name == QLatin1String("text/plain"))
        return QStringLiteral("document");
    if (type.inherits(QStringLiteral("text/plain")))
        return QStringLiteral("code");
    return QStringLiteral("unknown");
}

struct InstalledApp
{
    QString command;
    QStringList mimeTypes;
};

// Katmanlara kurulmuş uygulamalar (docs/uygulama-listesi.md). Komutları ve app_id'leri listede,
// destekledikleri türler katmandaki .desktop dosyalarında.
QList<InstalledApp> installedApps()
{
    QList<InstalledApp> apps;
    QFile file(qEnvironmentVariable("ANKAROS_USER_APPS",
                                    QStringLiteral("/var/lib/ankaros/uygulamalar.json")));
    if (!file.open(QIODevice::ReadOnly))
        return apps;
    const QString layers =
        qEnvironmentVariable("ANKAROS_LAYERS", QStringLiteral("/var/lib/ankaros/katmanlar"));
    const QJsonArray list =
        QJsonDocument::fromJson(file.readAll()).object().value(QLatin1String("apps")).toArray();
    for (const QJsonValue &value : list) {
        const QString command = value[QLatin1String("command")].toString();
        // "ankaros-katman debian -- code", terminal uygulamalarında "ankaros-terminal ... -e "
        // ile başlar
        const QStringList words = QProcess::splitCommand(command);
        const qsizetype index = words.indexOf(QLatin1String("ankaros-katman"));
        const QString layer = index >= 0 ? words.value(index + 1) : QString();
        if (layer.isEmpty() || layer.contains(u'/') || layer.startsWith(u'.'))
            continue;
        for (const QJsonValue &appId : value[QLatin1String("appIds")].toArray()) {
            QString id = appId.toString();
            // Terminal uygulamalarının kimliği "terminal.<katman>.<.desktop adı>"
            const QString prefix = QStringLiteral("terminal.%1.").arg(layer);
            if (id.startsWith(prefix))
                id = id.mid(prefix.size());
            if (id.isEmpty() || id.contains(u'/'))
                continue;
            QFile desktop(
                QStringLiteral("%1/%2/usr/share/applications/%3.desktop").arg(layers, layer, id));
            if (!desktop.open(QIODevice::ReadOnly))
                continue;
            const QStringList types = desktopMimeTypes(desktop.read(1024 * 1024));
            if (!types.isEmpty())
                apps.append({command, types});
            break;
        }
    }
    return apps;
}

} // namespace

QString icon(const QFileInfo &file)
{
    return kindOf(file);
}

QString description(const QFileInfo &file)
{
    const QString suffix = suffixOf(file);
    const QString upper = suffix.toUpper();
    if (file.isDir())
        return tr("Klasör");
    if (isWindowsProgram(suffix))
        return tr("Windows programı");
    if (suffix == QLatin1String("deb"))
        return tr("Debian paketi");
    if (suffix == QLatin1String("rpm"))
        return tr("Fedora paketi");
    if (suffix == QLatin1String("appimage"))
        return tr("AppImage uygulaması");
    const QString kind = kindOf(file);
    if (kind == QLatin1String("pdf"))
        return tr("PDF belgesi");
    if (suffix.isEmpty())
        return kind == QLatin1String("unknown") ? tr("Dosya") : tr("Metin belgesi");
    if (kind == QLatin1String("image"))
        return tr("%1 resmi").arg(suffix == QLatin1String("jpg") ? QStringLiteral("JPEG") : upper);
    if (kind == QLatin1String("audio"))
        return tr("%1 sesi").arg(upper);
    if (kind == QLatin1String("video"))
        return tr("%1 videosu").arg(upper);
    if (kind == QLatin1String("archive"))
        return tr("%1 arşivi").arg(upper);
    if (suffix == QLatin1String("txt"))
        return tr("Metin belgesi");
    if (kind == QLatin1String("document"))
        return tr("%1 belgesi").arg(upper);
    return tr("%1 dosyası").arg(upper);
}

QString size(qint64 bytes)
{
    if (bytes < 1024)
        return tr("%1 bayt").arg(bytes);
    static const char *const units[] = {"KB", "MB", "GB", "TB"};
    double value = double(bytes) / 1024;
    size_t unit = 0;
    while (value >= 1023.5 && unit + 1 < std::size(units)) {
        value /= 1024;
        ++unit;
    }
    // 10'un altında bir ondalık: "4,2 MB", "112 MB". Tam sayıda ondalık yazılmaz.
    const bool decimal = unit > 0 && value < 9.95 && std::abs(value - std::round(value)) >= 0.05;
    return QLocale(QLocale::Turkish).toString(value, 'f', decimal ? 1 : 0) + u' ' +
           QLatin1String(units[unit]);
}

QString date(const QDateTime &time, const QDateTime &now)
{
    if (!time.isValid())
        return {};
    const QString clock = time.toString(QStringLiteral("HH:mm"));
    const qint64 days = time.date().daysTo(now.date());
    if (days == 0)
        return tr("Bugün %1").arg(clock);
    if (days == 1)
        return tr("Dün %1").arg(clock);
    return QLocale(QLocale::Turkish).toString(time.date(), QStringLiteral("d MMMM yyyy"));
}

QString folded(const QString &text)
{
    QString result = text;
    result.replace(u'İ', u'i').replace(u'I', u'ı');
    return result.toLower();
}

int compareNames(const QString &a, const QString &b)
{
    // Harfin alfabedeki yeri. Türkçede olmayan q, w, x komşularının yanında. Harf olmayanlar önce.
    const auto rank = [](QChar c) {
        static const QString alphabet = QStringLiteral("abcçdefgğhıijklmnoöpqrsştuüvwxyz");
        const qsizetype index = alphabet.indexOf(c);
        return index >= 0     ? 0x10000 + int(index)
               : c.isLetter() ? 0x20000 + c.unicode()
                              : c.unicode();
    };
    const QString left = folded(a);
    const QString right = folded(b);
    const auto digit = [](QChar c) { return c >= u'0' && c <= u'9'; };
    qsizetype i = 0;
    qsizetype j = 0;
    while (i < left.size() && j < right.size()) {
        if (digit(left[i]) && digit(right[j])) {
            const auto number = [&digit](const QString &text, qsizetype &position) {
                while (position < text.size() && text[position] == u'0')
                    ++position;
                const qsizetype start = position;
                while (position < text.size() && digit(text[position]))
                    ++position;
                return QStringView(text).mid(start, position - start);
            };
            const QStringView x = number(left, i);
            const QStringView y = number(right, j);
            if (x.size() != y.size())
                return x.size() < y.size() ? -1 : 1;
            if (const int order = x.compare(y); order != 0)
                return order;
            continue;
        }
        if (left[i] != right[j])
            return rank(left[i]) < rank(right[j]) ? -1 : 1;
        ++i;
        ++j;
    }
    return i < left.size() ? 1 : j < right.size() ? -1 : 0;
}

QStringList desktopMimeTypes(const QByteArray &desktopFile)
{
    bool entry = false;
    for (const QByteArray &raw : desktopFile.split('\n')) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith('['))
            entry = line == "[Desktop Entry]";
        else if (entry && line.startsWith("MimeType="))
            return QString::fromUtf8(line.mid(9)).split(u';', Qt::SkipEmptyParts);
    }
    return {};
}

QStringList openCommand(const QString &path)
{
    const QFileInfo file(path);
    const QString suffix = suffixOf(file);
    if (isWindowsProgram(suffix) &&
        QFile::exists(QStringLiteral("/var/lib/ankaros/katmanlar/windows/surum")))
        return {QStringLiteral("ankaros-windows"), path};
    // Kurulum onay ve şifre ister. Windows katmanı yoksa Paket Merkezi önce onu kurar.
    if (isPackage(suffix))
        return {QStringLiteral("ankaros-packages"), QStringLiteral("--open"), path};

    const QMimeType type = QMimeDatabase().mimeTypeForFile(file);
    // Önce türün kendisi, sonra üst türleri (ör. text/x-c++src, text/plain)
    QStringList names = {type.name()};
    names += type.aliases();
    names += type.allAncestors();
    names.removeAll(QStringLiteral("application/octet-stream"));
    const QList<InstalledApp> apps = installedApps();
    for (const QString &name : std::as_const(names)) {
        for (const InstalledApp &app : apps) {
            if (app.mimeTypes.contains(name))
                return QProcess::splitCommand(app.command) + QStringList{path};
        }
    }
    return {};
}

} // namespace filetypes
