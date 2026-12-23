#pragma once

#include <QHash>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Kablolu ağın ve Wi-Fi'nin durumu ve ayarı (docs/ag.md). ankaros-network'ün soketine abone olur,
// durum her değiştiğinde özellikler güncellenir. Kabuk bunu Desktop.network olarak kullanır (alt
// çubuktaki simge, Ayarlar › Ağ).
class Network : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Ağ servisine bağlı ve durum biliniyor mu
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString interfaceName READ interfaceName NOTIFY changed)
    // Kablo takılı mı
    Q_PROPERTY(bool carrier READ carrier NOTIFY changed)
    // Kablo takılı ve bir IPv4 adresi var
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    // "dhcp" ya da "static"
    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString gateway READ gateway NOTIFY changed)
    Q_PROPERTY(QString dns READ dns NOTIFY changed)
    Q_PROPERTY(QString mac READ mac NOTIFY changed)
    // network.conf'taki statik ayar (elle girilen değerler)
    Q_PROPERTY(QString configAddress READ configAddress NOTIFY changed)
    Q_PROPERTY(QString configGateway READ configGateway NOTIFY changed)
    Q_PROPERTY(QString configDns READ configDns NOTIFY changed)

    // Wi-Fi kartı var mı. Yoksa arayüzde Wi-Fi hiç görünmez.
    Q_PROPERTY(bool wifiAvailable READ wifiAvailable NOTIFY changed)
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY changed)
    // Bilgisayarın donanım anahtarı kapalı
    Q_PROPERTY(bool wifiBlocked READ wifiBlocked NOTIFY changed)
    // "off", "disconnected", "connecting" ya da "connected"
    Q_PROPERTY(QString wifiState READ wifiState NOTIFY changed)
    Q_PROPERTY(bool wifiConnected READ wifiConnected NOTIFY changed)
    // İçinde olunan (ya da bağlanılan) ağ. Kimlik, ağ adının onaltılık hâlidir.
    Q_PROPERTY(QString wifiId READ wifiId NOTIFY changed)
    Q_PROPERTY(QString wifiName READ wifiName NOTIFY changed)
    // 1-3 çubuk
    Q_PROPERTY(int wifiSignal READ wifiSignal NOTIFY changed)
    Q_PROPERTY(QString wifiBand READ wifiBand NOTIFY changed)
    Q_PROPERTY(QString wifiSecurity READ wifiSecurity NOTIFY changed)
    Q_PROPERTY(QString wifiAddress READ wifiAddress NOTIFY changed)
    Q_PROPERTY(QString wifiGateway READ wifiGateway NOTIFY changed)
    Q_PROPERTY(QString wifiDns READ wifiDns NOTIFY changed)
    Q_PROPERTY(QString wifiMac READ wifiMac NOTIFY changed)
    // Çevredeki ve kayıtlı ağlar: id, name, signal (0-3, 0: kapsama dışında), security, secured,
    // saved, autoconnect, mode, address, gateway, dns
    Q_PROPERTY(QVariantList wifiNetworks READ wifiNetworks NOTIFY wifiNetworksChanged)

public:
    explicit Network(QObject *parent = nullptr);
    ~Network() override;

    bool available() const { return m_available; }
    QString interfaceName() const { return value("interface"); }
    bool carrier() const { return value("carrier") == QLatin1String("1"); }
    bool connected() const { return carrier() && !address().isEmpty(); }
    QString mode() const { return value("mode"); }
    QString address() const { return value("address"); }
    QString gateway() const { return value("gateway"); }
    QString dns() const { return value("dns"); }
    QString mac() const { return value("mac"); }
    QString configAddress() const { return value("config.address"); }
    QString configGateway() const { return value("config.gateway"); }
    QString configDns() const { return value("config.dns"); }

    bool wifiAvailable() const { return !value("wifi.interface").isEmpty(); }
    bool wifiEnabled() const { return value("wifi.enabled") == QLatin1String("1"); }
    bool wifiBlocked() const { return value("wifi.blocked") == QLatin1String("1"); }
    QString wifiState() const { return value("wifi.state"); }
    bool wifiConnected() const { return wifiState() == QLatin1String("connected"); }
    QString wifiId() const { return value("wifi.ssid"); }
    QString wifiName() const { return value("wifi.name"); }
    int wifiSignal() const { return value("wifi.signal").toInt(); }
    QString wifiBand() const { return value("wifi.band"); }
    QString wifiSecurity() const { return value("wifi.security"); }
    QString wifiAddress() const { return value("wifi.address"); }
    QString wifiGateway() const { return value("wifi.gateway"); }
    QString wifiDns() const { return value("wifi.dns"); }
    QString wifiMac() const { return value("wifi.mac"); }
    QVariantList wifiNetworks() const { return m_wifiNetworks; }

    // mode "dhcp" ya da "static". dns boşlukla ayrılmış adresler.
    Q_INVOKABLE void apply(const QString &mode, const QString &address, const QString &gateway,
                           const QString &dns);

    Q_INVOKABLE void setWifiEnabled(bool enabled);
    Q_INVOKABLE void scanWifi();
    // Kayıtlı ya da açık ağda password boş olabilir. Sonuç wifiConnectFinished ile gelir.
    Q_INVOKABLE void connectWifi(const QString &id, const QString &password);
    Q_INVOKABLE void forgetWifi(const QString &id);
    Q_INVOKABLE void setWifiAutoconnect(const QString &id, bool autoconnect);
    // Sonuç applied ya da applyFailed ile gelir
    Q_INVOKABLE void applyWifi(const QString &id, const QString &mode, const QString &address,
                               const QString &gateway, const QString &dns);
    // Elle yazılan ağ adının kimliği
    Q_INVOKABLE QString wifiIdOf(const QString &name) const;

signals:
    void changed();
    void applied();
    void applyFailed(const QString &message);
    void wifiNetworksChanged();
    // error başarılıysa boş
    void wifiConnectFinished(const QString &id, const QString &error);

private:
    QString value(const char *key) const { return m_values.value(QString::fromLatin1(key)); }
    void sendApply(const QStringList &command);
    void connectToService();
    void disconnectFromService();
    void readUpdates();

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reconnect;
    QByteArray m_buffer;
    QHash<QString, QString> m_values;
    QVariantList m_wifiNetworks;
    bool m_available = false;
};
