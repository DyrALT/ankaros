#pragma once

#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Takılı USB bellekler ve SD kartlar (docs/dosyalar.md). ankaros-disks'in soketine abone olur.
// Dosyalar'ın kenar çubuğu ve masaüstündeki bellek kartları kullanır.
class Disks : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // { id ("sda1"), name, state, path }. state: unmounted, mounted, ejecting ya da ejected
    // (çıkarıldı, artık çekilebilir). path bağlı değilse boş.
    Q_PROPERTY(QVariantList volumes READ volumes NOTIFY volumesChanged)

public:
    explicit Disks(QObject *parent = nullptr);
    ~Disks() override;

    QVariantList volumes() const { return m_volumes; }

    Q_INVOKABLE void mount(const QString &id);
    // Belleğin bütün bölümlerini ayırır. Bekleyen yazmalar bitince ejectFinished gelir.
    Q_INVOKABLE void eject(const QString &id);

signals:
    void volumesChanged();
    // error başarılıysa boş
    void mountFinished(const QString &id, const QString &error);
    void ejectFinished(const QString &id, const QString &error);

private:
    void connectToService();
    void disconnectFromService();
    void readUpdates();
    void setVolumes(const QVariantList &volumes);

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reconnect;
    QByteArray m_buffer;
    // "ok" satırı gelene kadar okunanlar
    QVariantList m_incoming;
    QVariantList m_volumes;
};
