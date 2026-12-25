#include "updates.h"

#include "socketrequest.h"

#include <cerrno>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <utility>

namespace {
constexpr const char *socketPath = "/run/ankaros/updates.sock";
constexpr int reconnectInterval = 2000;
} // namespace

Updates::Updates(QObject *parent)
    : QObject(parent)
{
    m_reconnect.setInterval(reconnectInterval);
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &Updates::connectToService);
    connectToService();
}

Updates::~Updates()
{
    disconnectFromService();
}

QDateTime Updates::checkedAt() const
{
    const qint64 seconds = m_fields.value(6).toLongLong();
    return seconds > 0 ? QDateTime::fromSecsSinceEpoch(seconds) : QDateTime();
}

void Updates::connectToService()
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
    connect(m_notifier, &QSocketNotifier::activated, this, &Updates::readUpdates);
}

void Updates::disconnectFromService()
{
    delete m_notifier;
    m_notifier = nullptr;
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
    m_buffer.clear();
    m_incoming.clear();
    m_incomingNotes.clear();
}

void Updates::readUpdates()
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
        m_reconnect.start();
        return;
    }
    for (qsizetype end; (end = m_buffer.indexOf('\n')) >= 0;) {
        const QString line = QString::fromUtf8(m_buffer.left(end));
        m_buffer.remove(0, end + 1);
        if (line.startsWith(QLatin1String("update\t"))) {
            m_incoming = line.split(QLatin1Char('\t'));
        } else if (line.startsWith(QLatin1String("note\t"))) {
            m_incomingNotes.append(line.section(QLatin1Char('\t'), 1));
        } else if (line == QLatin1String("ok")) {
            const QStringList fields = std::exchange(m_incoming, {});
            const QStringList notes = std::exchange(m_incomingNotes, {});
            if (fields != m_fields || notes != m_notes) {
                m_fields = fields;
                m_notes = notes;
                emit changed();
            }
        }
    }
}

void Updates::send(const QStringList &command)
{
    SocketRequest::send(this, socketPath, command,
                        [this](const QStringList &, const QString &error) {
                            if (!error.isEmpty())
                                emit failed(error);
                        });
}

void Updates::check()
{
    send({QStringLiteral("check")});
}

void Updates::download()
{
    send({QStringLiteral("download")});
}

void Updates::cancel()
{
    send({QStringLiteral("cancel")});
}

void Updates::goBack()
{
    send({QStringLiteral("back")});
}

void Updates::setAutomatic(bool automatic)
{
    send({QStringLiteral("automatic"), automatic ? QStringLiteral("yes") : QStringLiteral("no")});
}

void Updates::acknowledge()
{
    send({QStringLiteral("acknowledge")});
}
