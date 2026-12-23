#include "appearance.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <utility>

namespace {
const QString group = QStringLiteral("appearance");

// Vurgu rengi "#rrggbb" biçiminde mi (dosya ve ortam değişkeni güvenilmez)
bool isColor(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    return pattern.match(text).hasMatch();
}
} // namespace

QString Appearance::filePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           QStringLiteral("/ankaros/shell.conf");
}

Appearance::Appearance(QObject *parent)
    : QObject(parent)
    , m_settings(filePath(), QSettings::IniFormat)
{
    load();
    // QSettings dosyayı yeni bir dosya yazıp yerine taşıyarak kaydeder: dosyanın kendisi izlenirse
    // ilk kayıttan sonra izleme kopar. Bu yüzden klasör de izlenir, her değişiklikte dosya yeniden
    // eklenir.
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        load();
        watch();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        load();
        watch();
    });
    watch();
}

void Appearance::watch()
{
    const QFileInfo file(filePath());
    QDir().mkpath(file.absolutePath());
    if (!m_watcher.directories().contains(file.absolutePath()))
        m_watcher.addPath(file.absolutePath());
    if (file.exists() && !m_watcher.files().contains(file.absoluteFilePath()))
        m_watcher.addPath(file.absoluteFilePath());
}

void Appearance::load()
{
    m_settings.sync();
    m_settings.beginGroup(group);
    const auto text = [this](const char *key, const char *fallback) {
        return m_settings.value(QLatin1String(key), QLatin1String(fallback)).toString();
    };
    const auto flag = [this](const char *key, bool fallback) {
        return m_settings.value(QLatin1String(key), fallback).toBool();
    };
    bool darkMode = flag("darkMode", false);
    const QString side = text("windowButtonSide", "right");
    const QString style = text("windowButtonStyle", "icons");
    QString wallpaper = text("wallpaper", "ankara-tasi");
    const bool wallpaperOnLock = flag("wallpaperOnLock", true);
    QString accentMode = text("accentMode", "wallpaper");
    QString accentColor = text("accentColor", "").toLower();
    const QStringList pinnedApps = m_settings.value(QStringLiteral("pinnedApps")).toStringList();
    const bool customPinnedApps = m_settings.contains(QStringLiteral("pinnedApps"));
    const QString clockFormat = text("clockFormat", "24");
    const bool showDate = flag("showDate", true);
    const bool setupDone = flag("setupDone", false);
    QString keyboardLayout = text("keyboardLayout", "tr");
    const QStringList recentApps = m_settings.value(QStringLiteral("recentApps")).toStringList();
    const QString settingsRequest = text("settingsRequest", "");
    m_settings.endGroup();

    // Giriş ekranı: oturum yöneticisinin ilettiği kullanıcı tercihleri (bkz. appearance.h)
    if (qEnvironmentVariableIsSet("ANKAROS_DARK_MODE"))
        darkMode = qEnvironmentVariable("ANKAROS_DARK_MODE") == QLatin1String("true");
    if (qEnvironmentVariableIsSet("ANKAROS_WALLPAPER"))
        wallpaper = qEnvironmentVariable("ANKAROS_WALLPAPER");
    // Yalnızca kullanıcı bir renk seçtiyse iletilir, yoksa duvar kağıdından türetilir
    if (qEnvironmentVariableIsSet("ANKAROS_ACCENT")) {
        accentMode = QStringLiteral("custom");
        accentColor = qEnvironmentVariable("ANKAROS_ACCENT").toLower();
    }
    if (accentMode != QLatin1String("custom") || !isColor(accentColor)) {
        accentMode = QStringLiteral("wallpaper");
        accentColor.clear();
    }
    if (qEnvironmentVariableIsSet("ANKAROS_KEYBOARD_LAYOUT"))
        keyboardLayout = qEnvironmentVariable("ANKAROS_KEYBOARD_LAYOUT");

    if (darkMode == m_darkMode && side == m_windowButtonSide && style == m_windowButtonStyle &&
        wallpaper == m_wallpaper && wallpaperOnLock == m_wallpaperOnLock &&
        accentMode == m_accentMode && accentColor == m_accentColor && pinnedApps == m_pinnedApps &&
        customPinnedApps == m_customPinnedApps && clockFormat == m_clockFormat &&
        showDate == m_showDate && setupDone == m_setupDone && keyboardLayout == m_keyboardLayout &&
        recentApps == m_recentApps && settingsRequest == m_settingsRequest)
        return;
    m_darkMode = darkMode;
    m_windowButtonSide = side;
    m_windowButtonStyle = style;
    m_wallpaper = wallpaper;
    m_wallpaperOnLock = wallpaperOnLock;
    m_accentMode = accentMode;
    m_accentColor = accentColor;
    m_pinnedApps = pinnedApps;
    m_customPinnedApps = customPinnedApps;
    m_clockFormat = clockFormat;
    m_showDate = showDate;
    m_setupDone = setupDone;
    m_keyboardLayout = keyboardLayout;
    m_recentApps = recentApps;
    m_settingsRequest = settingsRequest;
    emit changed();
}

void Appearance::write(const QString &key, const QVariant &value)
{
    m_settings.beginGroup(group);
    m_settings.setValue(key, value);
    m_settings.endGroup();
    m_settings.sync();
}

namespace {

template <typename T> bool assign(T &member, const T &value)
{
    if (member == value)
        return false;
    member = value;
    return true;
}

} // namespace

void Appearance::setDarkMode(bool darkMode)
{
    if (assign(m_darkMode, darkMode)) {
        write(QStringLiteral("darkMode"), darkMode);
        emit changed();
    }
}

void Appearance::setWindowButtonSide(const QString &side)
{
    if (assign(m_windowButtonSide, side)) {
        write(QStringLiteral("windowButtonSide"), side);
        emit changed();
    }
}

void Appearance::setWindowButtonStyle(const QString &style)
{
    if (assign(m_windowButtonStyle, style)) {
        write(QStringLiteral("windowButtonStyle"), style);
        emit changed();
    }
}

void Appearance::setWallpaper(const QString &wallpaper)
{
    if (assign(m_wallpaper, wallpaper)) {
        write(QStringLiteral("wallpaper"), wallpaper);
        emit changed();
    }
}

void Appearance::setWallpaperOnLock(bool enabled)
{
    if (assign(m_wallpaperOnLock, enabled)) {
        write(QStringLiteral("wallpaperOnLock"), enabled);
        emit changed();
    }
}

void Appearance::setAccentMode(const QString &mode)
{
    if (mode != QLatin1String("wallpaper") && mode != QLatin1String("custom"))
        return;
    if (assign(m_accentMode, mode)) {
        write(QStringLiteral("accentMode"), mode);
        emit changed();
    }
}

void Appearance::setAccentColor(const QString &color)
{
    if (!isColor(color))
        return;
    if (assign(m_accentColor, color.toLower())) {
        write(QStringLiteral("accentColor"), m_accentColor);
        emit changed();
    }
}

void Appearance::setPinnedApps(const QStringList &apps)
{
    const bool wasCustom = std::exchange(m_customPinnedApps, true);
    if (assign(m_pinnedApps, apps) || !wasCustom) {
        write(QStringLiteral("pinnedApps"), apps);
        emit changed();
    }
}

void Appearance::setClockFormat(const QString &format)
{
    if (assign(m_clockFormat, format)) {
        write(QStringLiteral("clockFormat"), format);
        emit changed();
    }
}

void Appearance::setSetupDone(bool done)
{
    if (assign(m_setupDone, done)) {
        write(QStringLiteral("setupDone"), done);
        emit changed();
    }
}

void Appearance::setShowDate(bool show)
{
    if (assign(m_showDate, show)) {
        write(QStringLiteral("showDate"), show);
        emit changed();
    }
}

void Appearance::setKeyboardLayout(const QString &layout)
{
    if (assign(m_keyboardLayout, layout)) {
        write(QStringLiteral("keyboardLayout"), layout);
        emit changed();
    }
}

QVariantList Appearance::recentApps() const
{
    QVariantList apps;
    for (const QString &entry : m_recentApps) {
        const qsizetype separator = entry.indexOf(u'|');
        if (separator <= 0)
            continue;
        apps.append(QVariantMap{
            {QStringLiteral("app"), entry.mid(separator + 1)},
            {QStringLiteral("time"),
             QDateTime::fromMSecsSinceEpoch(entry.left(separator).toLongLong())},
        });
    }
    return apps;
}

void Appearance::noteAppUsed(const QString &app)
{
    // Panelde en fazla dört gösterilir, biraz fazlası saklanır (uygulamalardan biri kaldırılırsa
    // diye)
    constexpr qsizetype limit = 8;
    QStringList apps{QString::number(QDateTime::currentMSecsSinceEpoch()) + u'|' + app};
    for (const QString &entry : std::as_const(m_recentApps)) {
        if (apps.size() < limit && entry.section(u'|', 1) != app)
            apps.append(entry);
    }
    m_recentApps = apps;
    write(QStringLiteral("recentApps"), apps);
    emit changed();
}

void Appearance::requestSettingsPage(const QString &page)
{
    m_settingsRequest = page + u'|' + QString::number(QDateTime::currentMSecsSinceEpoch());
    write(QStringLiteral("settingsRequest"), m_settingsRequest);
    emit changed();
}
