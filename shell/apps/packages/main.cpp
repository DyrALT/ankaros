// Paket Merkezi (docs/paket-merkezi.md): .deb dosyalarını kurar, kurulu uygulamaları ve katmanları
// yönetir. İşi ankaros-apps servisi yapar, bu uygulama kullanıcının yetkisiyle çalışır.
//
//   ankaros-packages                 Keşfet sayfasıyla açılır
//   ankaros-packages --page apps     Uygulamalar (ya da layers: Katmanlar) sayfasıyla
//   ankaros-packages --app firefox   Keşfet'te uygulamanın sayfasıyla, --search metin aramayla
//   ankaros-packages --install vlc   uygulamanın sayfasını ve kurma onayını açar
//   ankaros-packages --open dosya    dosyayı kurar ya da (Windows programıysa) açar
//   ankaros-packages --screenshot d  açılıştan kısa süre sonra pencerenin görüntüsünü kaydedip
//   çıkar (CI). --dialog pick|install|remove|store ile bir iletişim penceresi de açılır
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>

#ifdef ANKAROS_SHELL_STATIC
// Mac'te modüller statik kütüphanedir, eklentileri elle kaydedilir.
Q_IMPORT_QML_PLUGIN(Ankaros_UIPlugin)
Q_IMPORT_QML_PLUGIN(Ankaros_SystemPlugin)
#endif

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("ankaros-packages"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Paket Merkezi"));
    // Wayland app_id: compositor pencereyi bununla uygulamaya bağlar (apps.json)
    QGuiApplication::setDesktopFileName(QStringLiteral("org.ankaros.packages"));

    const QStringList arguments = QCoreApplication::arguments();
    const auto option = [&](const char *name, const QString &fallback = {}) {
        const qsizetype index = arguments.indexOf(QLatin1String(name));
        return index >= 0 ? arguments.value(index + 1) : fallback;
    };

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({
        {QStringLiteral("page"), option("--page", QStringLiteral("discover"))},
        {QStringLiteral("file"), option("--open")},
        {QStringLiteral("dialog"), option("--dialog")},
        {QStringLiteral("app"), option("--app")},
        {QStringLiteral("install"), option("--install")},
        {QStringLiteral("search"), option("--search")},
        {QStringLiteral("screenshot"), option("--screenshot")},
    });
    engine.loadFromModule("Ankaros.Apps.Packages", "Main");

    return QGuiApplication::exec();
}
