/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_process.h"
#include "test_check.h"

#include <errno.h>
#include <poll.h>
#include <setjmp.h>
#include <signal.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

/* The stderr session log and the waits on fakes. Fork, the exit step, the reap and the clock are link time stubs, so
 * both ends of the tee run in this process: the game's end after a fork that answers a child number, the log child's
 * end after a fork that answers 0. The pipe and the control channel are the real descriptors the code makes. */

enum { TEXT_MAX = 65536, BLOCK = 12000, GAME = 100, FORKED = 101, TEE = 4242 };

#define STUB(type, symbol, ...)                                                                    \
    type stub_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol);                                    \
    type stub_##symbol(__VA_ARGS__)
#define REAL(type, symbol, ...) type real_##symbol(__VA_ARGS__) __asm__("__real_" #symbol)

typedef enum { GAME_END, CHILD_ASKED_TO_END, CHILD_OUTLIVES_GAME } Role;

static struct {
    Role role;
    bool running; /* A log run: its exit step is kept. */
    int forks, waits, exit_steps, polls;
    int stream_read, stream_write, control_game, control_child; /* As the code made them. */
    int peer_stream, peer_control;                              /* The far ends, held by the test. */
    pid_t pid;                                                  /* 0: the real one. */
    void (*exit_step)(void);
    jmp_buf child_end;
} fake;

static int console = -1; /* What stderr was before the log started. */
static int shown = -1;   /* The test's own stderr. */

static void check(bool condition, const char *description) {
    const bool restored = condition || shown < 0 || dup2(shown, STDERR_FILENO) >= 0;
    Test_Check(condition && restored, description);
}

REAL(int, pipe, int fds[2]);
STUB(int, pipe, int fds[2]) {
    const int result = real_pipe(fds);
    fake.stream_read = fds[0];
    fake.stream_write = fds[1];
    return result;
}

REAL(int, socketpair, int domain, int type, int protocol, int fds[2]);
STUB(int, socketpair, int domain, int type, int protocol, int fds[2]) {
    const int result = real_socketpair(domain, type, protocol, fds);
    fake.control_game = fds[0];
    fake.control_child = fds[1];
    return result;
}

static void put(int fd, const char *text, size_t size) {
    check(write(fd, text, size) == (ssize_t)size, "the bytes are written");
}

/* The game's output, more than one read of the tee takes. */
static const char *game_output(void) {
    static char text[BLOCK + 1];
    for (size_t i = 0; i < BLOCK; ++i)
        text[i] = i % 64 == 63 ? '\n' : (char)('a' + i % 26);
    return text;
}

STUB(pid_t, fork, void) {
    ++fake.forks;
    if (fake.role == GAME_END) {
        fake.peer_stream = dup(fake.stream_read);
        fake.peer_control = dup(fake.control_child);
        return TEE;
    }
    fake.peer_stream = dup(fake.stream_write);
    fake.peer_control = dup(fake.control_game);
    put(fake.peer_stream, game_output(), BLOCK);
    if (fake.role == CHILD_ASKED_TO_END) {
        put(fake.peer_control, "q", 1);
    } else {
        close(fake.peer_control); /* The game died: no request comes. */
        fake.peer_control = -1;
    }
    return 0;
}

REAL(int, poll, struct pollfd *fds, nfds_t count, int timeout);
STUB(int, poll, struct pollfd *fds, nfds_t count, int timeout) {
    /* A helper of the dead game writes one last line and ends. */
    if (fake.role == CHILD_OUTLIVES_GAME && ++fake.polls == 2) {
        put(fake.peer_stream, "helper line\n", 12);
        close(fake.peer_stream);
        fake.peer_stream = -1;
    }
    check(real_poll(fds, count, 0) > 0, "the tee never waits for bytes that cannot come");
    return real_poll(fds, count, timeout);
}

STUB(void, _exit, int status) {
    check(status == 0, "the log child ends clean");
    longjmp(fake.child_end, 1);
}

REAL(int, atexit, void (*step)(void));
STUB(int, atexit, void (*step)(void)) {
    /* The sanitizer registers its own step before main. */
    if (!fake.running)
        return real_atexit(step);
    ++fake.exit_steps;
    fake.exit_step = step;
    return 0;
}

REAL(pid_t, getpid, void);
STUB(pid_t, getpid, void) {
    return fake.pid ? fake.pid : real_getpid();
}

STUB(pid_t, waitpid, pid_t pid, int *status, int options) {
    (void)status;
    (void)options;
    check(pid == TEE, "the log child is the one reaped");
    char request = 0;
    check(recv(fake.peer_control, &request, 1, MSG_DONTWAIT | MSG_PEEK) == 1 && request == 'q',
          "the tee is asked to end before it is reaped");
    if (fake.waits++ == 0) {
        errno = EINTR;
        return -1;
    }
    return pid;
}

/* The clock and the wait of Sys_SleepUntil: a wait moves the clock and returns at once. */
static struct {
    uint64_t now;
    int waits;
    bool early, quit;
} nap;

STUB(uint64_t, SDL_GetTicksNS, void) {
    return nap.now;
}

STUB(int, ppoll, struct pollfd *fds, nfds_t count, const struct timespec *left,
     const sigset_t *mask) {
    (void)mask;
    const uint64_t asked = (uint64_t)left->tv_sec * 1000000000u + (uint64_t)left->tv_nsec;
    ++nap.waits;
    if (nap.quit) {
        Sys_WakeRequest();
        return real_poll(fds, count, 0);
    }
    nap.now += nap.early && nap.waits == 1 ? asked / 2 : asked;
    return 0;
}

static void read_text(int fd, char *text) {
    const ssize_t got = pread(fd, text, TEXT_MAX - 1, 0);
    check(got >= 0, "the file reads back");
    text[got] = '\0';
}

/* Starts a run in the given role with stderr in a memory file, and answers the log's file. */
static int start_run(Role role) {
    fake.role = role;
    fake.running = true;
    fake.forks = fake.polls = 0;
    const int log = memfd_create("session-log", 0);
    console = memfd_create("console", 0);
    check(log >= 0 && console >= 0 && dup2(console, STDERR_FILENO) >= 0, "the run's files open");
    return log;
}

static void tee_to(int log) {
    char path[64];
    check(snprintf(path, sizeof path, "/proc/self/fd/%d", log) > 0, "the path fits");
    Sys_TeeStderr(path);
}

static void end_run(int log) {
    check(shown >= 0 && dup2(shown, STDERR_FILENO) >= 0, "stderr comes back");
    if (fake.peer_stream >= 0)
        close(fake.peer_stream);
    if (fake.peer_control >= 0)
        close(fake.peer_control);
    close(console);
    close(log);
    fake.running = false;
}

/* The game's end: stderr goes into the pipe, a forked child's exit leaves the tee alone and the game's own exit gives
 * stderr back, asks the log child to end and reaps it. */
static void test_game_end(void) {
    static char text[TEXT_MAX];
    const int log = start_run(GAME_END);
    fake.pid = GAME;
    tee_to(log);
    check(fake.forks == 1 && fake.exit_steps == 1, "one log child and one exit step");
    tee_to(log);
    check(fake.forks == 1, "a second start is ignored");
    put(STDERR_FILENO, "teed line\n", 10);
    check(read(fake.peer_stream, text, sizeof text) == 10 && !memcmp(text, "teed line\n", 10),
          "stderr goes to the log child");

    Sys_LogNote("a note");
    read_text(log, text);
    check(!strcmp(text, "a note\n"), "the session log holds the note");
    read_text(console, text);
    check(!text[0], "the note is not on the original stderr");
    check(recv(fake.peer_control, text, 1, MSG_DONTWAIT) < 0, "and asks nothing of the log child");

    fake.pid = FORKED;
    fake.exit_step();
    check(fake.waits == 0 && recv(fake.peer_control, text, 1, MSG_DONTWAIT) < 0,
          "a forked child's exit does not end the game's log");
    put(STDERR_FILENO, "still teed\n", 11);
    check(read(fake.peer_stream, text, sizeof text) == 11,
          "the log takes the lines after the child's exit");

    fake.pid = GAME;
    fake.exit_step();
    check(fake.waits == 2, "an interrupted reap is tried again");
    put(STDERR_FILENO, "own line\n", 9);
    read_text(console, text);
    check(!strcmp(text, "own line\n"), "the exit gives stderr back");
    fake.exit_step();
    check(fake.waits == 2, "a second exit step does nothing");
    Sys_LogNote("late");
    read_text(log, text);
    check(!strcmp(text, "a note\n"), "a note after the end is dropped");
    fake.pid = 0;
    end_run(log);
}

/* The log child's end. A game that exits asks for the end, and the tee stops although a helper still holds stderr. A
 * game that dies asks for nothing, and the tee goes on until the helper's line and the end of the stream. */
static void test_child_end(Role role) {
    static char text[TEXT_MAX], copied[TEXT_MAX], expected[TEXT_MAX];
    const int log = start_run(role);
    if (!setjmp(fake.child_end)) {
        tee_to(log);
        check(false, "the log child ends through _exit");
    }
    const int ignored[] = {SIGINT, SIGTERM, SIGHUP, SIGPIPE};
    for (size_t i = 0; i < sizeof ignored / sizeof *ignored; ++i)
        check(signal(ignored[i], SIG_DFL) == SIG_IGN, "the log child ignores the game's signals");
    check(snprintf(expected, sizeof expected, "%s%s", game_output(),
                   role == CHILD_OUTLIVES_GAME ? "helper line\n" : "") > 0,
          "the text fits");
    read_text(log, text);
    check(!strcmp(text, expected), "the log holds every line");
    read_text(console, copied);
    check(!strcmp(copied, expected), "the original stderr got the same text");
    close(fake.stream_read);
    close(fake.control_child);
    end_run(log);
}

/* A sleep lasts to its deadline over an early wake, and a quit ends the longest one at once. */
static void test_sleep_and_wake(void) {
    nap.now = 5;
    nap.early = true;
    Sys_SleepUntil(1000000123u);
    check(nap.waits == 2 && nap.now == 1000000123u, "an early wake does not shorten the sleep");
    Sys_SleepUntil(0);
    check(nap.waits == 2, "a past deadline needs no wait");
    check(Sys_WakeInstall() == 0 && Sys_WakeFd() >= 0 && !Sys_WakeRequested(), "the wake installs");
    check(raise(SIGTERM) == 0 && Sys_WakeRequested(), "a quit signal asks for the quit");
    Sys_SleepUntil(UINT64_MAX);
    check(nap.waits == 2, "an asked quit ends the longest sleep");
    Sys_WakeReset();
    check(Sys_WakeFd() == -1 && !Sys_WakeRequested(), "reset closes the wake");
    check(Sys_WakeInstall() == 0, "the wake installs again");
    nap.quit = true;
    Sys_SleepUntil(UINT64_MAX);
    check(nap.waits == 3 && Sys_WakeRequested(), "a quit during the wait ends it");
    Sys_WakeReset();
    const int forks = fake.forks;
    Sys_TeeStderr(NULL);
    Sys_TeeStderr("");
    Sys_LogNote("dropped");
    check(fake.forks == forks, "no path starts no log");
    check(!Sys_Traced(), "no debugger holds the test");
}

/**
 * Runs the sleeps and both ends of a game's session log.
 *
 * @return 0 when every check passed.
 */
int main(void) {
    shown = dup(STDERR_FILENO);
    check(shown >= 0, "stderr is saved");
    test_sleep_and_wake();
    test_game_end();
    test_child_end(CHILD_ASKED_TO_END);
    test_child_end(CHILD_OUTLIVES_GAME);
    close(shown);
    return 0;
}
