#include "filetypes.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeDatabase>
#include <QMimeType>
#include <QProcess>
#include <QSaveFile>

#include <algorithm>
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

// Katmanlara kurulmuş uygulamalar (docs/uygulama-listesi.md). Komutları ve app_id'leri listede,
// destekledikleri türler katmandaki .desktop dosyalarında.
QList<App> installedApps()
{
    QList<App> apps;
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
            id += QLatin1String(".desktop");
            QFile desktop(
                QStringLiteral("%1/%2/kok/usr/share/applications/%3").arg(layers, layer, id));
            if (!desktop.open(QIODevice::ReadOnly))
                continue;
            const QStringList types = desktopMimeTypes(desktop.read(1024 * 1024));
            if (!types.isEmpty())
                apps.append({id, value[QLatin1String("name")].toString(), command, types});
            break;
        }
    }
    return apps;
}

// Dosyanın türü ve üst türleri (ör. text/x-c++src, text/plain), özelden genele
QStringList typesOf(const QString &path)
{
    const QMimeType type = QMimeDatabase().mimeTypeForFile(QFileInfo(path));
    QStringList names = {type.name()};
    names += type.aliases();
    names += type.allAncestors();
    names.removeAll(QStringLiteral("application/octet-stream"));
    // Word belgesi de bir zip'tir ama arşiv yöneticisi onun uygulaması değildir
    if (type.name() != QLatin1String("application/zip"))
        names.removeAll(QStringLiteral("application/zip"));
    return names;
}

QString mimeAppsPath()
{
    const QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
    return (config.isEmpty() ? QDir::homePath() + QStringLiteral("/.config") : config) +
           QStringLiteral("/mimeapps.list");
}

QByteArray readMimeApps()
{
    QFile file(mimeAppsPath());
    return file.open(QIODevice::ReadOnly) ? file.read(1024 * 1024) : QByteArray();
}

constexpr const char *defaultsSection = "[Default Applications]";

QHash<QString, QString> chosenApps()
{
    QHash<QString, QString> chosen;
    bool defaults = false;
    for (const QByteArray &raw : readMimeApps().split('\n')) {
        const QByteArray line = raw.trimmed();
        const qsizetype equals = line.indexOf('=');
        if (line.startsWith('['))
            defaults = line == defaultsSection;
        else if (defaults && equals > 0)
            chosen.insert(QString::fromUtf8(line.left(equals)).trimmed(),
                          QString::fromUtf8(line.mid(equals + 1)).section(u';', 0, 0).trimmed());
    }
    return chosen;
}

bool belongsTo(const Category &category, const QString &type)
{
    if (category.mimeTypes.contains(type))
        return true;
    // Resim, video ve ses türleri çoktur, listede yalnızca yaygın olanları yazar
    return (category.id == QLatin1String("image") || category.id == QLatin1String("video") ||
            category.id == QLatin1String("audio")) &&
           type.startsWith(category.id + u'/');
}

const Category *categoryOfTypes(const QStringList &types)
{
    for (const QString &type : types) {
        for (const Category &category : categories()) {
            if (belongsTo(category, type))
                return &category;
        }
    }
    return nullptr;
}

QList<App> openersForTypes(const QStringList &types, const Category *category)
{
    const QList<App> apps = installedApps();
    const QHash<QString, QString> chosen = chosenApps();
    QList<App> result;
    const auto add = [&result](const App &app) {
        if (std::none_of(result.cbegin(), result.cend(),
                         [&](const App &other) { return other.id == app.id; }))
            result.append(app);
    };
    // Türün kendisini açan, üst türünü açandan önce gelir
    for (const QString &type : types) {
        for (const App &app : apps) {
            if (app.id == chosen.value(type))
                add(app);
        }
        for (const QString &id : category ? category->preferred : QStringList()) {
            for (const App &app : apps) {
                if (app.id == id && app.mimeTypes.contains(type))
                    add(app);
            }
        }
        for (const App &app : apps) {
            if (app.mimeTypes.contains(type))
                add(app);
        }
    }
    return result;
}

bool writeDefault(const QStringList &types, const QString &appId)
{
    QDir().mkpath(QFileInfo(mimeAppsPath()).absolutePath());
    QSaveFile file(mimeAppsPath());
    const QByteArray list = withDefaultApp(readMimeApps(), types, appId);
    return file.open(QIODevice::WriteOnly) && file.write(list) == list.size() && file.commit();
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

const QList<Category> &categories()
{
    static const auto list = [](const char *text) {
        return QString::fromLatin1(text).split(u' ', Qt::SkipEmptyParts);
    };
    static const QList<Category> all = {
        {QStringLiteral("web"), tr("Web"),
         list("text/html application/xhtml+xml x-scheme-handler/http x-scheme-handler/https"),
         list("firefox-esr.desktop chromium.desktop"), list("firefox chromium")},
        {QStringLiteral("pdf"), tr("PDF"), list("application/pdf"),
         list("org.gnome.Papers.desktop"), list("papers firefox")},
        {QStringLiteral("document"), tr("Belge"),
         list("application/vnd.openxmlformats-officedocument.wordprocessingml.document "
              "application/msword application/vnd.oasis.opendocument.text application/rtf"),
         list("libreoffice-writer.desktop"), list("libreoffice")},
        {QStringLiteral("sheet"), tr("Tablo"),
         list("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet "
              "application/vnd.ms-excel application/vnd.oasis.opendocument.spreadsheet text/csv"),
         list("libreoffice-calc.desktop"), list("libreoffice")},
        {QStringLiteral("slides"), tr("Sunum"),
         list("application/vnd.openxmlformats-officedocument.presentationml.presentation "
              "application/vnd.ms-powerpoint application/vnd.oasis.opendocument.presentation"),
         list("libreoffice-impress.desktop"), list("libreoffice")},
        {QStringLiteral("text"), tr("Metin"), list("text/plain text/markdown"),
         list("org.gnome.TextEditor.desktop"), list("gnome-text-editor")},
        {QStringLiteral("image"), tr("Resim"),
         list("image/jpeg image/png image/gif image/webp image/bmp image/tiff image/svg+xml "
              "image/avif image/heif"),
         list("org.gnome.Loupe.desktop"), list("loupe gimp")},
        {QStringLiteral("video"), tr("Video"),
         list("video/mp4 video/x-matroska video/webm video/quicktime video/x-msvideo video/mpeg "
              "video/ogg"),
         list("vlc.desktop"), list("vlc")},
        {QStringLiteral("audio"), tr("Müzik"),
         list("audio/mpeg audio/flac audio/ogg audio/mp4 audio/x-wav audio/aac audio/x-opus+ogg "
              "audio/x-vorbis+ogg"),
         list("vlc.desktop"), list("vlc")},
    };
    return all;
}

const Category *categoryOf(const QString &path)
{
    return categoryOfTypes(typesOf(path));
}

QList<App> openers(const QString &path)
{
    const QStringList types = typesOf(path);
    return openersForTypes(types, categoryOfTypes(types));
}

QList<App> openersFor(const Category &category)
{
    return openersForTypes({category.mimeTypes.first()}, &category);
}

bool hasChosenOpener(const QString &path)
{
    const QString id = chosenApps().value(typesOf(path).value(0));
    const QList<App> apps = installedApps();
    return !id.isEmpty() &&
           std::any_of(apps.cbegin(), apps.cend(), [&id](const App &app) { return app.id == id; });
}

bool setDefaultOpener(const QString &path, const QString &appId)
{
    return writeDefault({typesOf(path).value(0)}, appId);
}

bool setDefaultOpener(const Category &category, const QString &appId)
{
    return writeDefault(category.mimeTypes, appId);
}

QByteArray withDefaultApp(const QByteArray &list, const QStringList &mimeTypes,
                          const QString &appId)
{
    QByteArray entries;
    for (const QString &type : mimeTypes)
        entries += type.toUtf8() + '=' + appId.toUtf8() + '\n';
    QByteArray result;
    bool defaults = false;
    bool written = false;
    for (const QByteArray &line : list.split('\n')) {
        const QByteArray text = line.trimmed();
        if (text.startsWith('[')) {
            defaults = text == defaultsSection;
            result += line + '\n';
            if (defaults && !written) {
                result += entries;
                written = true;
            }
            continue;
        }
        const QString type = QString::fromUtf8(text.left(text.indexOf('='))).trimmed();
        if (!defaults || !text.contains('=') || !mimeTypes.contains(type))
            result += line + '\n';
    }
    // split, sondaki satır sonundan sonra boş bir satır daha verir
    result.chop(1);
    if (!written) {
        if (!result.isEmpty() && !result.endsWith('\n'))
            result += '\n';
        result += QByteArray(defaultsSection) + '\n' + entries;
    }
    return result;
}

bool isInstaller(const QFileInfo &file)
{
    return !file.isDir() && isPackage(suffixOf(file));
}

QStringList openCommand(const App &app, const QString &path)
{
    return QProcess::splitCommand(app.command) + QStringList{path};
}

QStringList openCommand(const QString &path)
{
    const QString suffix = suffixOf(QFileInfo(path));
    if (isWindowsProgram(suffix) &&
        QFile::exists(QStringLiteral("/var/lib/ankaros/katmanlar/windows/surum")))
        return {QStringLiteral("ankaros-windows"), path};
    // Kurulum onay ve şifre ister. Windows katmanı yoksa Paket Merkezi önce onu kurar.
    if (isPackage(suffix))
        return {QStringLiteral("ankaros-packages"), QStringLiteral("--open"), path};
    const QList<App> apps = openers(path);
    return apps.isEmpty() ? QStringList() : openCommand(apps.first(), path);
}

} // namespace filetypes
