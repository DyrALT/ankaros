#pragma once

#include <QDateTime>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Sistem güncellemeleri (docs/guncelleme.md). ankaros-updates'in soketine abone olur. Ayarlar ›
// Güncelleme sayfası ve masaüstündeki güncelleme kartı kullanır.
class Updates : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // checking, current, available, downloading, preparing, ready, failed (denendi, açılamadı),
    // offline, error ya da unsupported (diske kurulu değil). Servise bağlanılamadıysa boş.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString version READ version NOTIFY changed)         // çalışan sürüm
    Q_PROPERTY(QString nextVersion READ nextVersion NOTIFY changed) // kurulacak ya da hazır olan
    Q_PROPERTY(QString previousVersion READ previousVersion NOTIFY changed)
    // Güncellemeden sonra kartı henüz görülmeyen sürüm, yoksa boş
    Q_PROPERTY(QString updatedVersion READ updatedVersion NOTIFY changed)
    Q_PROPERTY(double received READ received NOTIFY changed) // bayt
    Q_PROPERTY(double total READ total NOTIFY changed)
    Q_PROPERTY(QDateTime checkedAt READ checkedAt NOTIFY changed)
    Q_PROPERTY(bool automatic READ automatic NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QStringList notes READ notes NOTIFY changed)

public:
    explicit Updates(QObject *parent = nullptr);
    ~Updates() override;

    QString state() const { return m_fields.value(1); }
    QString version() const { return m_fields.value(2); }
    QString nextVersion() const { return m_fields.value(3); }
    double received() const { return m_fields.value(4).toDouble(); }
    double total() const { return m_fields.value(5).toDouble(); }
    QDateTime checkedAt() const;
    QString previousVersion() const { return m_fields.value(7); }
    bool automatic() const { return m_fields.value(8) == QLatin1String("yes"); }
    QString updatedVersion() const { return m_fields.value(9); }
    QString error() const { return m_fields.value(10); }
    QStringList notes() const { return m_notes; }

    Q_INVOKABLE void check();
    Q_INVOKABLE void download();
    Q_INVOKABLE void cancel();
    // Sonraki açılışta önceki sürüme döner
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void setAutomatic(bool automatic);
    // "Güncellendi" kartı görüldü
    Q_INVOKABLE void acknowledge();

signals:
    void changed();
    void failed(const QString &error);

private:
    void connectToService();
    void disconnectFromService();
    void readUpdates();
    void send(const QStringList &command);

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reconnect;
    QByteArray m_buffer;
    QStringList m_incoming;
    QStringList m_incomingNotes;
    // "update" satırının alanları (system/updates/main.cpp)
    QStringList m_fields;
    QStringList m_notes;
};
