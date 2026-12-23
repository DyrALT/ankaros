#include "disks.h"

#include "socketrequest.h"

#include <cerrno>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <utility>

namespace {
constexpr const char *socketPath = "/run/ankaros/disks.sock";
constexpr int reconnectInterval = 2000;

// "volume" satırı: bölüm, ad, durum, klasör ("-": bağlı değil)
QVariantMap parseVolume(const QStringList &fields)
{
    const QString path = fields.value(4);
    return {
        {QStringLiteral("id"), fields.value(1)},
        {QStringLiteral("name"), fields.value(2)},
        {QStringLiteral("state"), fields.value(3)},
        {QStringLiteral("path"), path == QLatin1String("-") ? QString() : path},
    };
}
} // namespace

Disks::Disks(QObject *parent)
    : QObject(parent)
{
    m_reconnect.setInterval(reconnectInterval);
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &Disks::connectToService);
    connectToService();
}

Disks::~Disks()
{
    disconnectFromService();
}

void Disks::connectToService()
{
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
    connect(m_notifier, &QSocketNotifier::activated, this, &Disks::readUpdates);
}

void Disks::disconnectFromService()
{
    delete m_notifier;
    m_notifier = nullptr;
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
    m_buffer.clear();
    m_incoming.clear();
}

void Disks::readUpdates()
{
    char chunk[4096];
    for (;;) {
        const ssize_t n = ::read(m_fd, chunk, sizeof chunk);
        if (n > 0) {
            m_buffer.append(chunk, n);
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && errno == EAGAIN)
            break;
        disconnectFromService();
        setVolumes({});
        m_reconnect.start();
        return;
    }
    // Ara durumlar da bildirilir: hızlı çıkan bellek "ejected" olduktan hemen sonra listeden düşer
    for (qsizetype end; (end = m_buffer.indexOf('\n')) >= 0;) {
        const QString line = QString::fromUtf8(m_buffer.left(end));
        m_buffer.remove(0, end + 1);
        if (line.startsWith(QLatin1String("volume\t"))) {
            m_incoming.append(parseVolume(line.split(QLatin1Char('\t'))));
        } else if (line == QLatin1String("ok")) {
            setVolumes(std::exchange(m_incoming, {}));
        }
    }
}

void Disks::setVolumes(const QVariantList &volumes)
{
    if (volumes == m_volumes)
        return;
    m_volumes = volumes;
    emit volumesChanged();
}

void Disks::mount(const QString &id)
{
    SocketRequest::send(
        this, socketPath, {QStringLiteral("mount"), id},
        [this, id](const QStringList &, const QString &error) { emit mountFinished(id, error); });
}

void Disks::eject(const QString &id)
{
    SocketRequest::send(
        this, socketPath, {QStringLiteral("eject"), id},
        [this, id](const QStringList &, const QString &error) { emit ejectFinished(id, error); },
        SocketRequest::noTimeout);
}
