#include "settingsbackup.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ankaros {

void backupSettings()
{
    char program[] = "/usr/libexec/ankaros/ayar-yedegi";
    char action[] = "kaydet";
    char *const arguments[] = {program, action, nullptr};
    // Servisler sinyalleri engeller (signalfd), betik engelli başlamasın
    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    sigset_t none;
    sigemptyset(&none);
    posix_spawnattr_setsigmask(&attributes, &none);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
    pid_t pid = -1;
    const int error = posix_spawn(&pid, program, nullptr, &attributes, arguments, environ);
    posix_spawnattr_destroy(&attributes);
    if (error != 0) {
        fprintf(stderr, "ayarlar yedeklenemedi: %s\n", strerror(error));
        return;
    }
    while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {
    }
}

} // namespace ankaros
