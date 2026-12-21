/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "sys_process.h"

#include <SDL3/SDL_timer.h>
#include <errno.h>
#include <time.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

/* The quit request is one flag everything polls. On POSIX it is also a self pipe, so a wait that polls descriptors
 * wakes at once with no timer: the byte is never read back, so every later wait returns at once too. */
static atomic_int quit_requested;

#ifdef _WIN32

/**
 * Windows takes no quit signals here: the window close is the quit.
 *
 * @return Always -1.
 */
int Sys_WakeInstall(void) {
    return -1;
}

/**
 * Windows has no wake pipe.
 *
 * @return Always -1.
 */
int Sys_WakeFd(void) {
    return -1;
}

/**
 * Tests the quit request flag.
 *
 * @return True once a quit was asked.
 */
bool Sys_WakeRequested(void) {
    return atomic_load(&quit_requested) != 0;
}

/** Sets the quit request flag. */
void Sys_WakeRequest(void) {
    atomic_store(&quit_requested, 1);
}

/** Clears the quit request flag. */
void Sys_WakeReset(void) {
    atomic_store(&quit_requested, 0);
}

/**
 * Sleeps until the deadline in 1 ms slices, so a quit request ends the wait.
 *
 * @param deadline_ns Deadline on the SDL tick clock.
 */
void Sys_SleepUntil(uint64_t deadline_ns) {
    while (!Sys_WakeRequested() && SDL_GetTicksNS() < deadline_ns)
        SDL_DelayNS(1000000);
}

/**
 * Sends stderr into the log file only, since a console window has no second stream to keep.
 *
 * @param path Log file path.
 */
void Sys_TeeStderr(const char *path) {
    if (freopen(path, "w", stderr))
        setvbuf(stderr, nullptr, _IONBF, 0);
}

/**
 * Tests the debugger flag of the process.
 *
 * @return True when a debugger is attached.
 */
bool Sys_Traced(void) {
    return IsDebuggerPresent() != 0;
}

#else

static int wake_pipe[2] = {-1, -1};
static atomic_int wake_installed;
static pid_t tee_child;
static int original_stderr = -1;

/**
 * Gives the read end of the wake pipe.
 *
 * @return The descriptor, or -1 before installation.
 */
int Sys_WakeFd(void) {
    return wake_pipe[0];
}

/**
 * Tests the quit request flag.
 *
 * @return True once a quit was asked.
 */
bool Sys_WakeRequested(void) {
    return atomic_load(&quit_requested) != 0;
}

/**
 * Sets the quit flag and writes the wake byte. Async signal safe: it only stores an atomic and calls write.
 */
void Sys_WakeRequest(void) {
    const int saved = errno;
    atomic_store(&quit_requested, 1);
    if (wake_pipe[1] >= 0) {
        ssize_t written;
        do
            written = write(wake_pipe[1], "q", 1);
        while (written < 0 && errno == EINTR);
    }
    errno = saved;
}

/**
 * The signal handler of SIGTERM and SIGINT.
 *
 * @param number Signal number, unused.
 */
static void on_signal(int number) {
    (void)number;
    Sys_WakeRequest();
}

/**
 * Makes the non blocking close on exec wake pipe once.
 *
 * @return 0 on success, -1 when the pipe cannot be made.
 */
static int make_pipe(void) {
    if (wake_pipe[0] >= 0)
        return 0;
    int fds[2];
    if (pipe(fds))
        return -1;
    for (int i = 0; i < 2; ++i) {
        fcntl(fds[i], F_SETFD, FD_CLOEXEC);
        fcntl(fds[i], F_SETFL, fcntl(fds[i], F_GETFL) | O_NONBLOCK);
    }
    wake_pipe[0] = fds[0];
    wake_pipe[1] = fds[1];
    return 0;
}

/**
 * Installs the quit signals with the reset on use flag, so a second signal is the default action and kills the process.
 *
 * @return 0 on success, -1 when the pipe or a signal handler cannot be set.
 */
int Sys_WakeInstall(void) {
    if (make_pipe())
        return -1;
    struct sigaction action = {0};
    action.sa_handler = on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESETHAND;
    if (sigaction(SIGTERM, &action, nullptr) || sigaction(SIGINT, &action, nullptr))
        return -1;
    atomic_store(&wake_installed, 1);
    return 0;
}

/**
 * Gives the signals back to their default action, closes the pipe and clears the request.
 */
void Sys_WakeReset(void) {
    if (atomic_exchange(&wake_installed, 0)) {
        struct sigaction action = {0};
        action.sa_handler = SIG_DFL;
        sigemptyset(&action.sa_mask);
        sigaction(SIGTERM, &action, nullptr);
        sigaction(SIGINT, &action, nullptr);
    }
    for (int i = 0; i < 2; ++i) {
        if (wake_pipe[i] >= 0)
            close(wake_pipe[i]);
        wake_pipe[i] = -1;
    }
    atomic_store(&quit_requested, 0);
}

/**
 * Sleeps until the deadline, polling the wake pipe for the time left so a quit request ends the wait at once.
 *
 * @param deadline_ns Deadline on the SDL tick clock.
 */
void Sys_SleepUntil(uint64_t deadline_ns) {
    for (;;) {
        const uint64_t now = SDL_GetTicksNS();
        if (now >= deadline_ns || Sys_WakeRequested())
            return;
        const uint64_t left_ns = deadline_ns - now;
        struct timespec left = {.tv_sec = (time_t)(left_ns / 1000000000u), .tv_nsec = (long)(left_ns % 1000000000u)};
        struct pollfd wake = {.fd = wake_pipe[0], .events = POLLIN};
        if (ppoll(&wake, 1, &left, nullptr) > 0 && (wake.revents & POLLIN))
            return;
    }
}

/**
 * Writes every byte of a buffer, retrying on interruption.
 *
 * @param fd Destination descriptor.
 * @param buffer Bytes to write.
 * @param size Byte count.
 */
static void write_all(int fd, const char *buffer, size_t size) {
    while (size) {
        const ssize_t written = write(fd, buffer, size);
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0)
            break;
        buffer += written;
        size -= (size_t)written;
    }
}

/**
 * Closes the tee at exit: the child drains the pipe and the parent reaps it.
 */
static void finish_tee(void) {
    if (!tee_child)
        return;
    fflush(stderr);
    dup2(original_stderr, STDERR_FILENO);
    close(original_stderr);
    while (waitpid(tee_child, nullptr, 0) < 0 && errno == EINTR) {
    }
}

/**
 * Forks a child that copies stderr into the log and to the original stderr, so nothing is lost when the process dies.
 *
 * @param path Log file path.
 */
void Sys_TeeStderr(const char *path) {
    if (tee_child)
        return;
    if (fcntl(STDERR_FILENO, F_GETFD) < 0 && errno == EBADF) {
        if (freopen(path, "w", stderr))
            setvbuf(stderr, nullptr, _IONBF, 0);
        return;
    }
    int log = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644), fds[2];
    if (log < 0)
        return;
    if (pipe(fds)) {
        close(log);
        return;
    }
    fflush(stderr);
    const pid_t pid = fork();
    if (pid < 0) {
        close(log);
        close(fds[0]);
        close(fds[1]);
        return;
    }
    if (!pid) {
        close(fds[1]);
        signal(SIGINT, SIG_IGN);
        signal(SIGTERM, SIG_IGN);
        signal(SIGHUP, SIG_IGN);
        signal(SIGPIPE, SIG_IGN);
        char buffer[4096];
        for (ssize_t got; (got = read(fds[0], buffer, sizeof buffer)) != 0;) {
            if (got < 0) {
                if (errno == EINTR)
                    continue;
                break;
            }
            write_all(STDERR_FILENO, buffer, (size_t)got);
            write_all(log, buffer, (size_t)got);
        }
        _exit(0);
    }
    close(fds[0]);
    close(log);
    original_stderr = fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 3);
    if (original_stderr >= 0 && atexit(finish_tee) == 0) {
        tee_child = pid;
        if (dup2(fds[1], STDERR_FILENO) >= 0)
            setvbuf(stderr, nullptr, _IONBF, 0);
    } else if (original_stderr >= 0) {
        close(original_stderr);
    }
    close(fds[1]);
    if (!tee_child)
        while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {
        }
}

/**
 * Tests /proc/self/status for a nonzero TracerPid.
 *
 * @return True when a debugger holds the process.
 */
bool Sys_Traced(void) {
    char text[2048];
    const int fd = open("/proc/self/status", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    const ssize_t got = read(fd, text, sizeof text - 1);
    close(fd);
    if (got <= 0)
        return false;
    text[got] = '\0';
    const char *at = strstr(text, "TracerPid:");
    if (!at)
        return false;
    at += strlen("TracerPid:");
    while (*at == ' ' || *at == '\t')
        ++at;
    return *at && *at != '0';
}

#endif
