/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The quit wake: see n64c_wake.h. A self pipe, because the waits already poll descriptors and a pipe needs no signal mask
 * in any thread (a signalfd would, and SDL and the audio device start threads this code never sees). */
#include "n64c_wake.h"
#include <stdatomic.h>

static atomic_int requested;

#ifdef _WIN32
int n64c_wake_install(void) { return -1; }
int n64c_wake_fd(void) { return -1; }
int n64c_wake_requested(void) { return atomic_load(&requested); }
void n64c_wake_request(void) { atomic_store(&requested, 1); }
void n64c_wake_reset(void) { atomic_store(&requested, 0); }
#else
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

static int pipe_fd[2] = {-1, -1};
static atomic_int installed;

int n64c_wake_fd(void) { return pipe_fd[0]; }
int n64c_wake_requested(void) { return atomic_load(&requested); }

void n64c_wake_request(void)
{
    int saved = errno;
    atomic_store(&requested, 1);
    if (pipe_fd[1] >= 0) {
        ssize_t n;
        do n = write(pipe_fd[1], "q", 1);
        while (n < 0 && errno == EINTR);
    }
    errno = saved;
}

static void on_signal(int number)
{
    (void)number;
    n64c_wake_request();
}

static int make_pipe(void)
{
    if (pipe_fd[0] >= 0) return 0;
    int fds[2];
    if (pipe(fds)) return -1;
    for (int i = 0; i < 2; i++) {
        fcntl(fds[i], F_SETFD, FD_CLOEXEC);
        fcntl(fds[i], F_SETFL, fcntl(fds[i], F_GETFL) | O_NONBLOCK);
    }
    pipe_fd[0] = fds[0];
    pipe_fd[1] = fds[1];
    return 0;
}

int n64c_wake_install(void)
{
    if (make_pipe()) return -1;
    struct sigaction action = {0};
    action.sa_handler = on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESETHAND; /* a second signal is the default action: kill */
    if (sigaction(SIGTERM, &action, NULL) || sigaction(SIGINT, &action, NULL)) return -1;
    atomic_store(&installed, 1);
    return 0;
}

void n64c_wake_reset(void)
{
    if (atomic_exchange(&installed, 0)) {
        struct sigaction action = {0};
        action.sa_handler = SIG_DFL;
        sigemptyset(&action.sa_mask);
        sigaction(SIGTERM, &action, NULL);
        sigaction(SIGINT, &action, NULL);
    }
    for (int i = 0; i < 2; i++) {
        if (pipe_fd[i] >= 0) close(pipe_fd[i]);
        pipe_fd[i] = -1;
    }
    atomic_store(&requested, 0);
}
#endif
