#include "applauncher.h"

#include <QDir>
#include <QLoggingCategory>
#include <QProcess>
#include <QProcessEnvironment>

Q_LOGGING_CATEGORY(lcLauncher, "ankaros.launcher")

QStringList AppLauncher::split(const QString &command) const
{
    return QProcess::splitCommand(command);
}

int AppLauncher::run(const QStringList &command, const QString &waylandDisplay)
{
    QStringList arguments = command;
    if (arguments.isEmpty()) {
        qCWarning(lcLauncher) << "Boş komut";
        return 0;
    }

    // startDetached değil: çıkış kodu gerekli. Uygulama yine de kendi oturumunda (setsid) çalışır.
    // Nesnenin sahibi yoktur, çünkü silinen QProcess süreci öldürür: süreç kapanınca silinir.
    auto *process = new QProcess;
    process->setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);
    process->setProcessChannelMode(QProcess::ForwardedChannels);
    process->setStandardInputFile(QProcess::nullDevice());
    process->setProgram(arguments.takeFirst());
    process->setArguments(arguments);

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("WAYLAND_DISPLAY"), waylandDisplay);
    // Compositor'ın kendisi eglfs ile ekrana çiziyor. Bu ayar uygulamalara geçerse Qt
    // uygulamaları da ekranı ele geçirmeye çalışır, onlar Wayland istemcisi olmalı.
    environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("wayland"));
    environment.remove(QStringLiteral("QT_QPA_EGLFS_INTEGRATION"));
    environment.remove(QStringLiteral("QT_WAYLAND_CLIENT_BUFFER_INTEGRATION"));
    environment.remove(QStringLiteral("QT_WAYLAND_IGNORE_BIND_DISPLAY"));
    // Compositor'ın ölçeği (Retina ekranlarda 2). Uygulamalar ölçeği Wayland çıktısından alır, bu
    // değişken de geçerse iki kez ölçeklenirler.
    environment.remove(QStringLiteral("QT_SCALE_FACTOR"));
    // Qt uygulamaları compositor'dan "kare çizildi" bildirimini (frame callback) 100 ms içinde
    // alamazsa pencereyi gizli sayıp çizmeyi bırakır. Yazılımsal çizimde (QEMU, softpipe) bir ekran
    // karesi bundan uzun sürebiliyor, ekran bir sonraki girdi olayına kadar eski kalıyordu.
    if (!environment.contains(QStringLiteral("QT_WAYLAND_FRAME_CALLBACK_TIMEOUT")))
        environment.insert(QStringLiteral("QT_WAYLAND_FRAME_CALLBACK_TIMEOUT"),
                           QStringLiteral("1000"));
    process->setProcessEnvironment(environment);

    process->setWorkingDirectory(QDir::homePath());

    process->start();
    // Yalnızca exec'in sonucu beklenir (birkaç ms), program yoksa hemen belli olur
    if (!process->waitForStarted()) {
        qCWarning(lcLauncher) << "Başlatılamadı:" << command.join(u' ') << process->errorString();
        delete process;
        return 0;
    }
    const int id = ++m_lastId;
    qCInfo(lcLauncher) << "Başlatıldı:" << command.join(u' ') << "pid" << process->processId();
    connect(process, &QProcess::finished, this,
            [this, process, id](int code, QProcess::ExitStatus status) {
                process->deleteLater();
                emit finished(id, status == QProcess::CrashExit || code != 0);
            });
    return id;
}
