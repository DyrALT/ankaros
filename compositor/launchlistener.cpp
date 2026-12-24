#include "launchlistener.h"

#include <QFile>
#include <QLoggingCategory>
#include <QSocketNotifier>

#include <cerrno>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcLaunchListener, "ankaros.launcher")

namespace {
// Bir komut satırının en uzunu: birkaç dosya yolu
constexpr size_t maxRequest = 64 * 1024;

// Gönderen ankaros'un kendi uygulaması mı. Katmandakiler (Debian, Windows...) oturumun çalışma
// klasörünü görür ama bağlama ad alanları başkadır: katmanın dışında program çalıştıramasınlar.
bool sameMounts(pid_t pid)
{
    struct stat own;
    struct stat other;
    return stat("/proc/self/ns/mnt", &own) == 0 &&
           stat(("/proc/" + std::to_string(pid) + "/ns/mnt").c_str(), &other) == 0 &&
           own.st_dev == other.st_dev && own.st_ino == other.st_ino;
}
} // namespace

LaunchListener::~LaunchListener()
{
    if (m_fd < 0)
        return;
    close(m_fd);
    unlink(m_path.constData());
}

void LaunchListener::listen()
{
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QByteArray path = QFile::encodeName(runtime + QStringLiteral("/ankaros-baslat"));
    sockaddr_un address{};
    if (m_fd >= 0 || runtime.isEmpty() || path.size() >= qsizetype(sizeof address.sun_path))
        return;
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, path.constData(), size_t(path.size()));

    const int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return;
    // Çöken bir oturumdan kalan soket
    unlink(path.constData());
    const int on = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_PASSCRED, &on, sizeof on) != 0 ||
        bind(fd, reinterpret_cast<const sockaddr *>(&address), sizeof address) != 0 ||
        chmod(path.constData(), 0600) != 0) {
        qCWarning(lcLaunchListener) << "Başlatma soketi açılamadı:" << std::strerror(errno);
        close(fd);
        return;
    }
    m_fd = fd;
    m_path = path;
    auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, &LaunchListener::read);
}

void LaunchListener::read()
{
    QByteArray data(maxRequest, Qt::Uninitialized);
    for (;;) {
        iovec part = {data.data(), maxRequest};
        alignas(cmsghdr) char control[CMSG_SPACE(sizeof(ucred))];
        msghdr message{};
        message.msg_iov = &part;
        message.msg_iovlen = 1;
        message.msg_control = control;
        message.msg_controllen = sizeof control;
        const ssize_t size = recvmsg(m_fd, &message, MSG_CMSG_CLOEXEC);
        if (size <= 0)
            return;
        ucred sender{};
        const cmsghdr *header = CMSG_FIRSTHDR(&message);
        if (header && header->cmsg_level == SOL_SOCKET && header->cmsg_type == SCM_CREDENTIALS)
            std::memcpy(&sender, CMSG_DATA(header), sizeof sender);
        if ((message.msg_flags & MSG_TRUNC) || sender.pid <= 0 || !sameMounts(sender.pid)) {
            qCWarning(lcLaunchListener) << "Başlatma isteği reddedildi, süreç" << sender.pid;
            continue;
        }
        emit requested(QString::fromUtf8(data.constData(), size).split(QChar(u'\0')));
    }
}
