#pragma once

#include <QByteArray>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// Dosyalar ve Paket Merkezi'nden gelen "bu uygulamayı başlat" istekleri. Gönderen taraf:
// shell/qml/Ankaros/System/launchrequest.h (biçim orada).
class LaunchListener : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    using QObject::QObject;
    ~LaunchListener() override;

    // Soketi açar (XDG_RUNTIME_DIR/ankaros-baslat)
    Q_INVOKABLE void listen();

signals:
    void requested(const QStringList &command);

private:
    void read();

    int m_fd = -1;
    QByteArray m_path;
};
