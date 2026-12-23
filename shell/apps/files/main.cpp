// Dosyalar (docs/dosyalar.md): dosya yöneticisi.
//
//   ankaros-files                 ev klasörüyle açılır
//   ankaros-files yol             klasörü açar, dosyaysa bulunduğu klasörde seçer
//   ankaros-files --trash         çöp kutusuyla
//   ankaros-files --screenshot d  açılıştan kısa süre sonra pencerenin görüntüsünü kaydedip çıkar
//   (CI).
//   --view grid|list ile görünüm, --show menu|details|conflict|openwith|missing|password ile menü
//   ya da iletişim penceresi seçilir
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>

#ifdef ANKAROS_SHELL_STATIC
// Mac'te modüller statik kütüphanedir, eklentileri elle kaydedilir.
Q_IMPORT_QML_PLUGIN(Ankaros_UIPlugin)
Q_IMPORT_QML_PLUGIN(Ankaros_SystemPlugin)
Q_IMPORT_QML_PLUGIN(Ankaros_FilesPlugin)
#endif

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    // Görünüm (ızgara, liste) ~/.config/ankaros/ankaros-files.conf'ta saklanır
    QGuiApplication::setOrganizationName(QStringLiteral("ankaros"));
    QGuiApplication::setApplicationName(QStringLiteral("ankaros-files"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Dosyalar"));
    // Wayland app_id: compositor pencereyi bununla uygulamaya bağlar (apps.json)
    QGuiApplication::setDesktopFileName(QStringLiteral("org.ankaros.files"));

    QStringList arguments = QCoreApplication::arguments().mid(1);
    const auto take = [&](const char *name) {
        const qsizetype index = arguments.indexOf(QLatin1String(name));
        if (index < 0)
            return QString();
        const QString value = arguments.value(index + 1);
        arguments.remove(index, qMin<qsizetype>(2, arguments.size() - index));
        return value;
    };
    const QString screenshot = take("--screenshot");
    const QString view = take("--view");
    const QString show = take("--show");
    const bool trash = arguments.removeAll(QStringLiteral("--trash")) > 0;
    const QString path =
        arguments.isEmpty() ? QString() : QFileInfo(arguments.first()).absoluteFilePath();

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({
        {QStringLiteral("path"), path},
        {QStringLiteral("trash"), trash},
        {QStringLiteral("view"), view},
        {QStringLiteral("show"), show},
        {QStringLiteral("screenshot"), screenshot},
    });
    engine.loadFromModule("Ankaros.Apps.Files", "Main");

    return QGuiApplication::exec();
}
