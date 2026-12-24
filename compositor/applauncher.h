#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// Uygulamaları compositor'a bağlanacak şekilde başlatır ve ne zaman kapandıklarını haber verir.
class AppLauncher : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // Komut satırını parçalarına ayırır: "foot --title 'iki kelime'"
    Q_INVOKABLE QStringList split(const QString &command) const;
    // Parçalara ayrılmış komutu başlatır: dosya adındaki boşluk ve tırnaklar bozulmaz.
    // waylandDisplay: compositor'ın soket adı (WaylandCompositor.socketName).
    // Başlatmanın numarası döner, başlatılamadıysa 0.
    Q_INVOKABLE int run(const QStringList &command, const QString &waylandDisplay);

signals:
    // Başlatılan süreç kapandı. failed: çöktü ya da hata koduyla çıktı
    void finished(int id, bool failed);

private:
    int m_lastId = 0;
};
