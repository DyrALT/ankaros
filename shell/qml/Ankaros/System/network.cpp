#include "network.h"

#include "socketrequest.h"

#include <QLoggingCategory>

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcNetwork, "ankaros.network")

namespace {
constexpr const char *socketPath = "/run/ankaros/network.sock";
constexpr int reconnectInterval = 2000;
// Servis bağlanmayı en çok 30 sn dener
constexpr int connectTimeout = 40000;

// Boş alan protokolde "-" ile yazılır
QStringList configFields(const QString &mode, const QString &address, const QString &gateway,
                         const QString &dns)
{
    if (mode != QLatin1String("static"))
        return {mode};
    QStringList fields = {mode, address, gateway, dns.simplified()};
    for (QString &field : fields) {
        if (field.isEmpty())
            field = QStringLiteral("-");
    }
    return fields;
}

// "wifi.network" satırı: kimlik, ad, çubuk, güvenlik, kayıtlı, kendiliğinden bağlan, IP ayarı
QVariantMap parseWifiNetwork(const QStringList &fields)
{
    const QString security = fields.value(4);
    return {
        {QStringLiteral("id"), fields.value(1)},
        {QStringLiteral("name"), fields.value(2)},
        {QStringLiteral("signal"), fields.value(3).toInt()},
        {QStringLiteral("security"), security},
        {QStringLiteral("secured"),
         security != QLatin1String("open") && security != QLatin1String("owe")},
        {QStringLiteral("saved"), fields.value(5) == QLatin1String("1")},
        {QStringLiteral("autoconnect"), fields.value(6) == QLatin1String("1")},
        {QStringLiteral("mode"), fields.value(7, QStringLiteral("dhcp"))},
        {QStringLiteral("address"), fields.value(8)},
        {QStringLiteral("gateway"), fields.value(9)},
        {QStringLiteral("dns"), fields.value(10)},
    };
}
} // namespace

Network::Network(QObject *parent)
    : QObject(parent)
{
    m_reconnect.setInterval(reconnectInterval);
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &Network::connectToService);
    connectToService();
}

Network::~Network()
{
    disconnectFromService();
}

void Network::connectToService()
{
    // "watch" komutu cevaptan sonra bağlantıyı açık tutar, servis her değişiklikte yeni durumu
    // ve ardından "ok" satırını gönderir.
    m_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    qstrncpy(address.sun_path, socketPath, sizeof address.sun_path);
    static const QByteArray watch = "watch\n";
    if (m_fd < 0 || ::connect(m_fd, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0 ||
        ::send(m_fd, watch.constData(), watch.size(), MSG_NOSIGNAL) != watch.size()) {
        disconnectFromService();
        m_reconnect.start();
        return;
    }
    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &Network::readUpdates);
}

void Network::disconnectFromService()
{
    delete m_notifier;
    m_notifier = nullptr;
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
    m_buffer.clear();
    // Kopuk servisin eski değerleri "bağlı" göstermeye devam etmesin; geri gelince yeniden okunur
    if (m_available || !m_values.isEmpty()) {
        m_available = false;
        m_values.clear();
        m_wifiNetworks.clear();
        emit wifiNetworksChanged();
        emit changed();
    }
}

void Network::readUpdates()
{
    char chunk[4096];
    for (;;) {
        const ssize_t n = ::read(m_fd, chunk, sizeof chunk);
        if (n > 0) {
            m_buffer.append(chunk, n);
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            break;
        qCInfo(lcNetwork) << "Ağ servisiyle bağlantı koptu, yeniden bağlanılacak";
        disconnectFromService();
        m_reconnect.start();
        return;
    }
    // Her güncelleme "ok" satırıyla biter, son tam güncelleme kullanılır
    const qsizetype end = m_buffer.lastIndexOf("ok\n");
    if (end < 0)
        return;
    const QByteArray block = m_buffer.left(end);
    m_buffer.remove(0, end + 3);
    const qsizetype start = block.lastIndexOf("ok\n");
    QHash<QString, QString> values;
    QVariantList wifiNetworks;
    for (const QString &line : QString::fromUtf8(start < 0 ? block : block.mid(start + 3))
                                   .split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const qsizetype tab = line.indexOf(QLatin1Char('\t'));
        if (line.startsWith(QLatin1String("wifi.network\t")))
            wifiNetworks.append(parseWifiNetwork(line.split(QLatin1Char('\t'))));
        else if (tab > 0)
            values.insert(line.left(tab), line.mid(tab + 1));
    }
    m_values = values;
    m_available = true;
    // Liste ancak değişince bildirilir: her bildirimde görünen satırlar yeniden oluşur
    if (wifiNetworks != m_wifiNetworks) {
        m_wifiNetworks = wifiNetworks;
        emit wifiNetworksChanged();
    }
    emit changed();
}

void Network::apply(const QString &mode, const QString &address, const QString &gateway,
                    const QString &dns)
{
    sendApply(QStringList{QStringLiteral("set")} + configFields(mode, address, gateway, dns));
}

void Network::applyWifi(const QString &id, const QString &mode, const QString &address,
                        const QString &gateway, const QString &dns)
{
    sendApply(QStringList{QStringLiteral("wifi"), QStringLiteral("set"), id} +
              configFields(mode, address, gateway, dns));
}

void Network::sendApply(const QStringList &command)
{
    SocketRequest::send(this, socketPath, command,
                        [this](const QStringList &, const QString &error) {
                            if (error.isEmpty())
                                emit applied();
                            else
                                emit applyFailed(error);
                        });
}

void Network::setWifiEnabled(bool enabled)
{
    SocketRequest::send(
        this, socketPath,
        {QStringLiteral("wifi"), enabled ? QStringLiteral("on") : QStringLiteral("off")});
}

void Network::scanWifi()
{
    SocketRequest::send(this, socketPath, {QStringLiteral("wifi"), QStringLiteral("scan")});
}

void Network::connectWifi(const QString &id, const QString &password)
{
    QStringList command = {QStringLiteral("wifi"), QStringLiteral("connect"), id};
    if (!password.isEmpty())
        command << password;
    SocketRequest::send(
        this, socketPath, command,
        [this, id](const QStringList &, const QString &error) {
            emit wifiConnectFinished(id, error);
        },
        connectTimeout);
}

void Network::forgetWifi(const QString &id)
{
    SocketRequest::send(this, socketPath, {QStringLiteral("wifi"), QStringLiteral("forget"), id});
}

void Network::setWifiAutoconnect(const QString &id, bool autoconnect)
{
    SocketRequest::send(this, socketPath,
                        {QStringLiteral("wifi"), QStringLiteral("autoconnect"), id,
                         autoconnect ? QStringLiteral("yes") : QStringLiteral("no")});
}

QString Network::wifiIdOf(const QString &name) const
{
    return QString::fromLatin1(name.toUtf8().toHex());
}
