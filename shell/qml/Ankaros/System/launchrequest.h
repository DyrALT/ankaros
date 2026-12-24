#pragma once

// Dosyalar ve Paket Merkezi'nin açtığı uygulamaları compositor'a başlatır
// (compositor/launchlistener.cpp): alt çubukta "Açılıyor…" görünür, açılamayan uygulama fark
// edilir. İstek, oturumun çalışma klasöründeki Unix soketine tek parça gönderilir: komutun
// parçaları NUL ile ayrılır. Katmanlardaki uygulamaların istekleri reddedilir.
// Ankaros.System ve Ankaros.Files birbirine bağlı olmadığı için
// yalnızca başlık dosyasıdır.
#include <QByteArray>
#include <QFile>
#include <QString>
#include <QStringList>

#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace launchrequest {

// Compositor dinlemiyorsa (Mac önizlemesi) false, uygulamayı çağıran kendisi başlatır
inline bool send(const QStringList &command)
{
    const QByteArray path = QFile::encodeName(qEnvironmentVariable("XDG_RUNTIME_DIR") +
                                              QStringLiteral("/ankaros-baslat"));
    sockaddr_un address{};
    if (command.isEmpty() || path.size() >= qsizetype(sizeof address.sun_path))
        return false;
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, path.constData(), size_t(path.size()));

    const int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd < 0)
        return false;
    const QByteArray data = command.join(QChar(u'\0')).toUtf8();
    const ssize_t sent = sendto(fd, data.constData(), size_t(data.size()), 0,
                                reinterpret_cast<const sockaddr *>(&address), sizeof address);
    close(fd);
    return sent == data.size();
}

} // namespace launchrequest
