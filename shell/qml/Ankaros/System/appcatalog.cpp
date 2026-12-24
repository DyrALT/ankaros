#include "appcatalog.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QProcess>
#include <QUrl>

#include <unistd.h>

Q_LOGGING_CATEGORY(lcCatalog, "ankaros.catalog")

AppCatalog::AppCatalog(QObject *parent)
    : QObject(parent)
{
    const QString path =
        qEnvironmentVariable("ANKAROS_APPS", QStringLiteral("/etc/ankaros/apps.json"));
    // Mac önizlemesinde /etc/ankaros yoktur, modüle gömülü liste kullanılır
    m_systemPath = QFile::exists(path) ? path : QStringLiteral(":/qt/qml/Ankaros/System/apps.json");
    m_userPath = qEnvironmentVariable("ANKAROS_USER_APPS",
                                      QStringLiteral("/var/lib/ankaros/uygulamalar.json"));
    m_windowsPath = qEnvironmentVariable(
        "ANKAROS_WINDOWS_APPS",
        QStringLiteral("/var/lib/ankaros/windows/%1/uygulamalar.json").arg(getuid()));
    reload();
    // Servis dosyayı yeni bir dosyayla değiştirir (rename), bu yüzden klasör de izlenir
    const QString directory = QFileInfo(m_userPath).absolutePath();
    if (QFileInfo::exists(directory))
        m_watcher.addPath(directory);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &AppCatalog::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &AppCatalog::reload);
}

void AppCatalog::reload()
{
    const QStringList names = m_names;
    const QStringList pinned = m_pinned;
    const QHash<QString, QString> commands = m_commands;
    const QHash<QString, QString> namesByAppId = m_namesByAppId;
    const QVariantMap icons = m_icons;
    m_names.clear();
    m_pinned.clear();
    m_commands.clear();
    m_icons.clear();
    m_namesByAppId.clear();
    m_windowsApps.clear();
    load(m_systemPath);
    if (QFile::exists(m_userPath)) {
        load(m_userPath);
        m_watcher.addPath(m_userPath);
    }
    loadWindowsApps();
    if (m_names != names || m_pinned != pinned || m_commands != commands ||
        m_namesByAppId != namesByAppId || m_icons != icons)
        emit changed();
}

void AppCatalog::loadWindowsApps()
{
    // Klasörler ilk Windows programında oluşur, oluşana kadar üstleri izlenir
    const QFileInfo folder(QFileInfo(m_windowsPath).absolutePath());
    for (const QString &path : {folder.absolutePath(), folder.absoluteFilePath(), m_windowsPath}) {
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
    }
    // Üst klasöre herkes yazabilir: başkasının açtığı bir klasördeki komutlar listeye girmesin
    if (!QFile::exists(m_windowsPath) || folder.isSymLink() || folder.ownerId() != getuid())
        return;
    // Katman silinince programlar diskte kalır ama açılamaz
    if (!qEnvironmentVariableIsSet("ANKAROS_WINDOWS_APPS") &&
        !QFile::exists(QStringLiteral("/var/lib/ankaros/katmanlar/windows/surum")))
        return;
    const qsizetype first = m_names.size();
    load(m_windowsPath);
    m_windowsApps = m_names.mid(first);
}

bool AppCatalog::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcCatalog) << "Uygulama listesi açılamadı:" << path << file.errorString();
        return false;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) {
        qCWarning(lcCatalog) << "Uygulama listesi okunamadı:" << path << "konum" << error.offset
                             << error.errorString();
        return false;
    }

    const QJsonArray apps = document.object().value(QLatin1String("apps")).toArray();
    for (const QJsonValue &value : apps) {
        const QJsonObject app = value.toObject();
        const QString name = app.value(QLatin1String("name")).toString();
        // Henüz yazılmamış bir uygulamanın yer tutucusunu kurulan uygulama doldurur (ör. Metin
        // Düzenleyici, docs/paket-merkezi.md)
        const bool placeholder = m_names.contains(name) && !m_commands.contains(name);
        if (name.isEmpty() || (m_names.contains(name) && !placeholder)) {
            qCWarning(lcCatalog) << "Adı boş ya da tekrarlanan uygulama atlandı:" << name;
            continue;
        }
        if (!placeholder)
            m_names.append(name);
        if (app.value(QLatin1String("pinned")).toBool())
            m_pinned.append(name);
        const QString command = app.value(QLatin1String("command")).toString();
        if (!command.isEmpty())
            m_commands.insert(name, command);
        // Dosya yoksa (uygulama kaldırıldı) ya da bozuksa resim yok sayılır, AppIcon genel simgeye
        // döner
        const QString icon = app.value(QLatin1String("icon")).toString();
        if (QFileInfo::exists(icon))
            m_icons.insert(name, QUrl::fromLocalFile(icon).toString());
        for (const QJsonValue &appId : app.value(QLatin1String("appIds")).toArray())
            m_namesByAppId.insert(appId.toString(), name);
    }
    qCInfo(lcCatalog) << m_names.size() << "uygulama okundu:" << path;
    return true;
}

QStringList AppCatalog::launchable() const
{
    QStringList names;
    for (const QString &name : m_names) {
        if (m_commands.contains(name))
            names.append(name);
    }
    return names;
}

QString AppCatalog::command(const QString &name) const
{
    return m_commands.value(name);
}

QString AppCatalog::nameForAppId(const QString &appId) const
{
    return m_namesByAppId.value(appId, appId);
}

QString AppCatalog::nameForCommand(const QStringList &command) const
{
    QString name;
    qsizetype longest = 0;
    for (auto app = m_commands.cbegin(); app != m_commands.cend(); ++app) {
        const QStringList parts = QProcess::splitCommand(app.value());
        if (parts.size() > longest && command.mid(0, parts.size()) == parts) {
            name = app.key();
            longest = parts.size();
        }
    }
    return name;
}
