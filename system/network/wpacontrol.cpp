#include "wpacontrol.h"

#include <cstdio>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace ankaros {

namespace {

constexpr int replyTimeout = 1000; // ms

int connectTo(const std::string &server, const std::string &local)
{
    const int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    sockaddr_un from{};
    sockaddr_un to{};
    from.sun_family = to.sun_family = AF_UNIX;
    snprintf(from.sun_path, sizeof from.sun_path, "%s", local.c_str());
    snprintf(to.sun_path, sizeof to.sun_path, "%s", server.c_str());
    // wpa_supplicant cevabı bu adrese gönderir
    unlink(local.c_str());
    if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&from), sizeof from) != 0 ||
        connect(fd, reinterpret_cast<sockaddr *>(&to), sizeof to) != 0) {
        if (fd >= 0)
            ::close(fd);
        unlink(local.c_str());
        return -1;
    }
    return fd;
}

std::string exchange(int fd, const std::string &command)
{
    char buffer[8192];
    // Zaman aşımına uğramış eski bir isteğin cevabı bu isteğinki sanılmasın
    while (recv(fd, buffer, sizeof buffer, 0) > 0) {
    }
    if (send(fd, command.data(), command.size(), MSG_NOSIGNAL) !=
        static_cast<ssize_t>(command.size()))
        return {};
    pollfd wait{fd, POLLIN, 0};
    if (poll(&wait, 1, replyTimeout) <= 0)
        return {};
    const ssize_t n = recv(fd, buffer, sizeof buffer, 0);
    std::string reply(buffer, n > 0 ? static_cast<size_t>(n) : 0);
    while (!reply.empty() && reply.back() == '\n')
        reply.pop_back();
    return reply;
}

} // namespace

bool WpaControl::open(const std::string &interface)
{
    close();
    const std::string server = "/run/wpa_supplicant/" + interface;
    m_request = connectTo(server, "/run/ankaros/wpa-istek");
    m_event = connectTo(server, "/run/ankaros/wpa-olay");
    if (m_request < 0 || m_event < 0 || exchange(m_event, "ATTACH") != "OK") {
        close();
        return false;
    }
    return true;
}

void WpaControl::close()
{
    for (int *fd : {&m_request, &m_event}) {
        if (*fd >= 0)
            ::close(*fd); // epoll'den de kendiliğinden çıkar
        *fd = -1;
    }
}

std::string WpaControl::request(const std::string &command)
{
    return m_request < 0 ? std::string() : exchange(m_request, command);
}

std::vector<std::string> WpaControl::events()
{
    std::vector<std::string> events;
    char buffer[4096];
    ssize_t n;
    while (m_event >= 0 && (n = recv(m_event, buffer, sizeof buffer, 0)) > 0) {
        std::string event(buffer, static_cast<size_t>(n));
        if (event.size() > 3 && event[0] == '<')
            event.erase(0, event.find('>') + 1);
        events.push_back(event);
    }
    return events;
}

} // namespace ankaros
