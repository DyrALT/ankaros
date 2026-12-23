#pragma once

#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// Paket Merkezi'nin veri kaynağı: kurulu paketler, katmanlar ve süren iş. ankaros-apps'in soketine
// abone olur (docs/katmanlar.md, "izle"). Şifreler yalnızca sokete yazılır, saklanmaz.
class Packages : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool available READ available NOTIFY changed)
    // { package, name, layer (başlık), layerId, version, size (KiB), launchable }
    Q_PROPERTY(QVariantList apps READ apps NOTIFY changed)
    // { id, title, installed, count, size (KiB) }
    Q_PROPERTY(QVariantList layers READ layers NOTIFY changed)
    // Süren iş: { kind, name, stage, percent (-1: bilinmiyor), step, total, stoppable,
    // remaining (depo-kur: sıradakilerin kimlikleri) }, yoksa boş
    Q_PROPERTY(QVariantMap job READ job NOTIFY changed)
    // Başarısız olan son iş: { kind, target, title, message }, yoksa boş
    Q_PROPERTY(QVariantMap failure READ failure NOTIFY failureChanged)
    // İstek gönderildi, iş henüz başlamadı (şifre denetleniyor)
    Q_PROPERTY(bool pending READ pending NOTIFY pendingChanged)

public:
    explicit Packages(QObject *parent = nullptr);
    ~Packages() override;

    bool available() const { return m_available; }
    QVariantList apps() const { return m_apps; }
    QVariantList layers() const { return m_layers; }
    QVariantMap job() const { return m_job; }
    QVariantMap failure() const { return m_failure; }
    bool pending() const { return m_pending; }

    // Ev klasöründeki ve alt klasörlerindeki .deb, .rpm, AppImage, .exe ve .msi dosyaları, yeniden
    // eskiye: { path, name, folder, size (KiB) }
    Q_INVOKABLE QVariantList files() const;
    // Dosyanın bilgileri: { package, version, maintainer, size (KiB), layer (katman kimliği), error
    // }
    Q_INVOKABLE QVariantMap info(const QString &path) const;
    // kind: kur (target: dosya yolu), depo-kur (katalog kimlikleri ya da paket adları, virgülle),
    // kaldir (katman kimliği/paket), katman-kur,
    // katman-sil, katman-guncelle (katman kimliği)
    Q_INVOKABLE void start(const QString &kind, const QString &target, const QString &title,
                           const QString &password);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void clearFailure();
    // Uygulamayı açar (AppCatalog'daki komut)
    Q_INVOKABLE void launch(const QString &command) const;
    // Windows programı mı (.exe, .msi). Kurulmaz, kullanıcının yetkisiyle açılır (docs/windows.md).
    Q_INVOKABLE bool isWindowsFile(const QString &path) const;
    Q_INVOKABLE void openWindowsFile(const QString &path) const;
    // Wine'ın program kaldırma penceresi
    Q_INVOKABLE void removeWindowsApps() const;

signals:
    void changed();
    void failureChanged();
    void pendingChanged();
    // İş başladı: onay penceresi kapanabilir
    void started();
    // İş başlamadan reddedildi (ör. şifre yanlış)
    void refused(const QString &message);

private:
    void connectToService();
    void disconnectFromService();
    void readUpdates();
    void apply(const QString &block);
    void setPending(bool pending);

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reconnect;
    QByteArray m_buffer;
    QVariantList m_apps;
    QVariantList m_layers;
    QVariantMap m_job;
    QVariantMap m_failure;
    bool m_available = false;
    bool m_pending = false;
};
