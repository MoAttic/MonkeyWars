/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_process.h"

#include <SDL3/SDL_timer.h>
#include <errno.h>
#include <time.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_note.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

/* The quit request is one flag everything polls. On POSIX it is also a self pipe, so a wait that polls descriptors
 * wakes at once with no timer: the byte is never read back, so every later wait returns at once too. */
static atomic_int quit_requested;

/* stderr itself is the session log, where no second stream is kept. */
static bool stderr_is_log;

/** Makes stderr write at once, so a crash loses no line of the log. */
static void unbuffer_stderr(void) {
    if (setvbuf(stderr, nullptr, _IONBF, 0) != 0)
        (void)fprintf(stderr, "log: the session log stays buffered\n");
}

uint64_t Sys_SleepSlice(uint64_t now_ns, uint64_t deadline_ns) {
    if (now_ns >= deadline_ns)
        return 0u;
    const uint64_t left = deadline_ns - now_ns;
    return left < 1000000u ? left : 1000000u;
}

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
 * Sleeps until the deadline in slices of at most 1 ms, so a quit request ends the wait. The last slice is the time left,
 * and the precise delay keeps a wait under a millisecond from becoming a whole one.
 *
 * @param deadline_ns Deadline on the SDL tick clock.
 */
void Sys_SleepUntil(uint64_t deadline_ns) {
    uint64_t slice;
    while (!Sys_WakeRequested() && (slice = Sys_SleepSlice(SDL_GetTicksNS(), deadline_ns)) != 0u)
        SDL_DelayPrecise(slice);
}

/**
 * Sends stderr into the log file only, since a console window has no second stream to keep.
 *
 * @param path Log file path.
 */
void Sys_TeeStderr(const char *path) {
    if (!path || !*path || !freopen(path, "w", stderr))
        return;
    stderr_is_log = true;
    unbuffer_stderr();
}

/**
 * Writes a note into the log file, which is stderr here.
 *
 * @param line The note.
 */
void Sys_LogNote(const char *line) {
    if (stderr_is_log)
        (void)fprintf(stderr, "%s\n", line);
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
static pid_t tee_owner; /* A forked child inherits the exit step and must not end its parent's tee. */
static int original_stderr = -1;
static int tee_control = -1; /* A byte sent here ends the tee. */
static int note_log = -1;    /* The log of the tee. It shares the child's offset, so both append. */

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
        const int flags = fcntl(fds[i], F_GETFL);
        if (flags < 0 || fcntl(fds[i], F_SETFD, FD_CLOEXEC) < 0 ||
            fcntl(fds[i], F_SETFL, (int)((unsigned)flags | (unsigned)O_NONBLOCK)) < 0) {
            close(fds[0]);
            close(fds[1]);
            return -1;
        }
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
    action.sa_flags = (int)SA_RESETHAND;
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
        if (ppoll(&wake, 1, &left, nullptr) > 0 && ((unsigned)wake.revents & (unsigned)POLLIN) != 0u)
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
 * Copies one read of the stream into the log and to the original stderr.
 *
 * @param stream Read end of the stderr pipe.
 * @param log Log file descriptor.
 * @param limit Most bytes to take.
 * @return Bytes copied, 0 at the end of the stream, or -1 when the read failed.
 */
static ssize_t tee_copy(int stream, int log, size_t limit) {
    char buffer[4096];
    ssize_t got;
    do
        got = read(stream, buffer, limit < sizeof buffer ? limit : sizeof buffer);
    while (got < 0 && errno == EINTR);
    if (got > 0) {
        write_all(STDERR_FILENO, buffer, (size_t)got);
        write_all(log, buffer, (size_t)got);
    }
    return got;
}

/**
 * The tee child's loop. A game that exits asks for the end: the tee copies what the pipe holds then and stops, since a
 * helper the game started (a sanitizer's symbolizer, for one) can hold the pipe open until the game is gone. A game that
 * dies asks for nothing: the tee goes on until the last writer closes the pipe, so the crash helper's lines are kept.
 *
 * @param stream Read end of the stderr pipe.
 * @param control The child's end of the control socket.
 * @param log Log file descriptor.
 */
static void tee_run(int stream, int control, int log) {
    struct pollfd wait[2] = {{.fd = stream, .events = POLLIN}, {.fd = control, .events = POLLIN}};
    for (;;) {
        if (poll(wait, 2, -1) < 0) {
            if (errno == EINTR)
                continue;
            return;
        }
        if (wait[1].revents) {
            char request;
            if (recv(control, &request, 1, 0) == 1) {
                int left = 0;
                if (ioctl(stream, FIONREAD, &left))
                    return;
                while (left > 0) {
                    const ssize_t got = tee_copy(stream, log, (size_t)left);
                    if (got <= 0)
                        return;
                    left -= (int)got;
                }
                return;
            }
            wait[1].fd = -1; /* The game died without a request. */
        }
        if (wait[0].revents && tee_copy(stream, log, SIZE_MAX) <= 0)
            return;
    }
}

/**
 * Closes a descriptor that is open.
 *
 * @param fd Descriptor, or a negative number for none.
 */
static void close_open(int fd) {
    if (fd >= 0)
        close(fd);
}

/**
 * Ends the tee at exit: gives stderr back, asks the child to finish and reaps it.
 */
static void finish_tee(void) {
    if (!tee_child || getpid() != tee_owner)
        return;
    if (fflush(stderr) != 0)
        (void)dprintf(original_stderr, "log: the end of the session log was not written: %s\n", strerror(errno));
    dup2(original_stderr, STDERR_FILENO);
    close(original_stderr);
    while (send(tee_control, "q", 1, MSG_NOSIGNAL) < 0 && errno == EINTR) {
    }
    close(tee_control);
    close_open(note_log);
    note_log = -1;
    while (waitpid(tee_child, nullptr, 0) < 0 && errno == EINTR) {
    }
    tee_child = 0; /* A failed start before this one may have registered the exit step twice. */
}

/**
 * Gives a program that was started with no stderr the log in its place.
 *
 * @param path Log file path.
 * @return True when there was none, so nothing has to be copied.
 */
static bool stderr_reopened(const char *path) {
    if (fcntl(STDERR_FILENO, F_GETFD) >= 0 || errno != EBADF)
        return false;
    if (freopen(path, "w", stderr)) {
        stderr_is_log = true;
        unbuffer_stderr();
    }
    return true;
}

/**
 * Runs the forked child until the program ends. It does not return.
 *
 * @param stream Pipe that carries stderr.
 * @param control Socket pair of the quit message.
 * @param log Log file.
 */
[[noreturn]] static void tee_child_run(const int stream[2], const int control[2], int log) {
    close(stream[1]);
    close(control[0]);
    (void)signal(SIGINT, SIG_IGN);
    (void)signal(SIGTERM, SIG_IGN);
    (void)signal(SIGHUP, SIG_IGN);
    (void)signal(SIGPIPE, SIG_IGN);
    tee_run(stream[0], control[1], log);
    _exit(0);
}

/**
 * Forks a child that copies stderr into the log and to the original stderr, so nothing is lost when the process dies.
 *
 * @param path Log file path.
 */
void Sys_TeeStderr(const char *path) {
    if (tee_child || !path || !*path)
        return;
    if (stderr_reopened(path))
        return;
    int stream[2] = {-1, -1}, control[2] = {-1, -1};
    const int log = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    original_stderr = fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 3);
    pid_t pid = -1;
    const bool opened = log >= 0 && original_stderr >= 0;
    const bool piped = opened && !pipe(stream) && !socketpair(AF_UNIX, SOCK_STREAM, 0, control);
    if (piped && !atexit(finish_tee)) {
        fcntl(control[0], F_SETFD, FD_CLOEXEC);
        if (fflush(stderr) != 0)
            (void)dprintf(original_stderr, "log: stderr was not flushed: %s\n", strerror(errno));
        pid = fork();
    }
    if (!pid)
        tee_child_run(stream, control, log);
    if (pid > 0) {
        tee_child = pid;
        tee_owner = getpid();
        tee_control = control[0];
        note_log = fcntl(log, F_DUPFD_CLOEXEC, 3);
        if (dup2(stream[1], STDERR_FILENO) >= 0)
            unbuffer_stderr();
    } else {
        (void)fprintf(stderr, "log: cannot write the session log %s: %s\n", path, strerror(errno));
        close_open(original_stderr);
        close_open(control[0]);
    }
    const int spent[] = {log, stream[0], stream[1], control[1]};
    for (size_t i = 0; i < sizeof spent / sizeof *spent; ++i)
        close_open(spent[i]);
}

/**
 * Writes a note into the log file and nowhere else. The line and its end go out in one write, so no other line splits it.
 *
 * @param line The note.
 */
void Sys_LogNote(const char *line) {
    char text[COM_NOTE_BYTES + 1];
    const int length = snprintf(text, sizeof text, "%.*s\n", COM_NOTE_BYTES - 1, line);
    if (length <= 0)
        return;
    if (note_log >= 0)
        write_all(note_log, text, (size_t)length);
    else if (stderr_is_log)
        (void)fputs(text, stderr);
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
    /* Matched at a line start: the process name above it may hold the same text, but never a raw newline. */
    const char *at = strstr(text, "\nTracerPid:");
    if (!at)
        return false;
    at += strlen("\nTracerPid:");
    while (*at == ' ' || *at == '\t')
        ++at;
    return *at && *at != '0';
}

#endif
