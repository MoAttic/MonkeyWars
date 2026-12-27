/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sys_process.c and the command line of sys_options.c: the wake pipe from install to reset, sleeps
 * to a deadline, the video driver variables and command lines at their limits. */
#include "sys/sys_crash.h"
#include "sys/sys_options.h"
#include "sys/sys_process.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include "test_harness.h"

#include <SDL3/SDL.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

/* The link options --wrap send the clock reads and the waits of the sleep to these. While a sleep
 * is tested the clock is this number, and a wait adds its timeout to it and returns at once. */
static struct {
    bool on;
    uint64_t now_ns;
    int waits;
    SDL_Semaphore *waiting; /* when set, the next wait lets the quit thread ask during it */
    SDL_Semaphore *asked;
} fake;

uint64_t real_ticks_ns(void) __asm__("__real_SDL_GetTicksNS");
uint64_t fake_ticks_ns(void) __asm__("__wrap_SDL_GetTicksNS");
int real_ppoll(struct pollfd *fds, nfds_t count, const struct timespec *timeout,
               const sigset_t *mask) __asm__("__real_ppoll");
int fake_ppoll(struct pollfd *fds, nfds_t count, const struct timespec *timeout,
               const sigset_t *mask) __asm__("__wrap_ppoll");

uint64_t fake_ticks_ns(void) {
    return fake.on ? fake.now_ns : real_ticks_ns();
}

int fake_ppoll(struct pollfd *fds, nfds_t count, const struct timespec *timeout,
               const sigset_t *mask) {
    if (!fake.on)
        return real_ppoll(fds, count, timeout, mask);
    Test_Check(count == 1 && fds[0].fd == Sys_WakeFd() && fds[0].events == POLLIN && !mask,
               "the sleep waits on the wake pipe");
    Test_Check(timeout && (timeout->tv_sec > 0 || timeout->tv_nsec > 0) &&
                   timeout->tv_nsec < 1000000000,
               "the wait has a timeout");
    ++fake.waits;
    if (fake.waiting) {
        SDL_SignalSemaphore(fake.waiting);
        SDL_WaitSemaphore(fake.asked);
        fake.waiting = nullptr;
    }
    int queued = 0;
    Test_Check(ioctl(fds[0].fd, FIONREAD, &queued) == 0, "the pipe tells what it holds");
    if (queued > 0) {
        fds[0].revents = POLLIN;
        return 1;
    }
    fake.now_ns += (uint64_t)timeout->tv_sec * UINT64_C(1000000000) + (uint64_t)timeout->tv_nsec;
    fds[0].revents = 0;
    return 0;
}

static size_t drain(int fd) {
    size_t total = 0;
    char bytes[4096];
    ssize_t got;
    while ((got = read(fd, bytes, sizeof bytes)) > 0) {
        for (ssize_t i = 0; i < got; ++i)
            Test_Check(bytes[i] == 'q', "only wake bytes are in the pipe");
        total += (size_t)got;
    }
    Test_Check(got < 0 && errno == EAGAIN, "an empty wake pipe does not block");
    return total;
}

static void (*handler_of(int number))(int) {
    struct sigaction current;
    Test_Check(sigaction(number, NULL, &current) == 0, "the handler reads");
    return current.sa_handler;
}

/* Asks to quit from another thread, once the sleep waits. */
static int ask_for_quit(void *unused) {
    (void)unused;
    SDL_Semaphore *waiting = fake.waiting;
    SDL_Semaphore *asked = fake.asked;
    SDL_WaitSemaphore(waiting);
    Sys_WakeRequest();
    SDL_SignalSemaphore(asked);
    return 0;
}

static void wake_lifecycle(Run *run) {
    Test_Check(Sys_WakeFd() == -1 && !Sys_WakeRequested(), "no wake before install");
    Sys_WakeRequest();
    Test_Check(Sys_WakeRequested() && Sys_WakeFd() == -1, "a request needs no pipe");
    Sys_WakeReset();
    Test_Check(!Sys_WakeRequested(), "reset clears the request");

    Test_Check(Sys_WakeInstall() == 0, "installed");
    const int fd = Sys_WakeFd();
    Test_Check(fd >= 0 && Sys_WakeInstall() == 0 && Sys_WakeFd() == fd,
               "a second install keeps the pipe");
    Test_Check(((unsigned)fcntl(fd, F_GETFL) & (unsigned)O_NONBLOCK) != 0u &&
                   ((unsigned)fcntl(fd, F_GETFD) & (unsigned)FD_CLOEXEC) != 0u,
               "the pipe neither blocks nor survives an exec");
    Digest_Number(run, drain(fd));
    errno = 1337;
    for (int i = 0; i < 3; ++i)
        Sys_WakeRequest();
    Test_Check(errno == 1337, "a request keeps errno");
    Digest_Number(run, drain(fd));
    Test_Check(Sys_WakeRequested(), "draining does not take the request back");
    /* One page of pipe, so a few thousand requests overfill it. */
    const int room = fcntl(fd, F_SETPIPE_SZ, 4096);
    Test_Check(room >= 4096, "the pipe shrinks");
    errno = 1337;
    for (int i = 0; i <= room; ++i)
        Sys_WakeRequest();
    Test_Check(errno == 1337, "a full pipe neither blocks nor changes errno");
    Test_Check(drain(fd) == (size_t)room, "the full pipe drains");

    Sys_WakeReset();
    Test_Check(Sys_WakeFd() == -1 && !Sys_WakeRequested(), "reset closes the pipe");
    Test_Check(fcntl(fd, F_GETFD) < 0 && errno == EBADF, "the read end is closed");
    Sys_WakeReset();

    static const int quits[] = {SIGINT, SIGTERM};
    for (size_t i = 0; i < 2; ++i) {
        Test_Check(Sys_WakeInstall() == 0 && raise(quits[i]) == 0 && Sys_WakeRequested(),
                   "a quit signal asks");
        Digest_Number(run, drain(Sys_WakeFd()));
        Digest_Number(run, handler_of(quits[i]) == SIG_DFL);
        Digest_Number(run, handler_of(quits[1 - i]) == SIG_DFL);
        Sys_WakeReset();
        Test_Check(handler_of(SIGINT) == SIG_DFL && handler_of(SIGTERM) == SIG_DFL,
                   "reset gives the signals back");
    }
}

static void sleeps(Run *run) {
    fake.on = true;
    fake.now_ns = UINT64_C(1000000);
    fake.waits = 0;
    Sys_SleepUntil(0);
    Test_Check(fake.waits == 0, "a passed deadline waits for nothing");
    Test_Check(Sys_WakeInstall() == 0, "installed");
    /* The second pass only looks for growth, so it sleeps at the fastest rate only. */
    for (size_t i = run->first ? 0 : RATE_COUNT - 1; i < RATE_COUNT; ++i) {
        const uint64_t deadline = fake.now_ns + UINT64_C(1000000000) / test_rates[i];
        const int before = fake.waits;
        Sys_SleepUntil(deadline);
        Test_Check(fake.now_ns == deadline && fake.waits == before + 1,
                   "the sleep waits once, up to its deadline");
    }
    const uint64_t start = fake.now_ns;
    fake.waiting = SDL_CreateSemaphore(0);
    fake.asked = SDL_CreateSemaphore(0);
    SDL_Semaphore *waiting = fake.waiting;
    Test_Check(waiting && fake.asked, "two semaphores");
    Sys_Thread *thread = Sys_ThreadStart("quit", ask_for_quit, NULL);
    Test_Check(thread != NULL, "a thread");
    const int before = fake.waits;
    Sys_SleepUntil(start + UINT64_C(5000000000));
    Test_Check(Sys_WakeRequested() && fake.waits == before + 1 && fake.now_ns == start,
               "a request ends the sleep");
    Sys_SleepUntil(UINT64_MAX);
    Test_Check(fake.waits == before + 1, "a standing request lets no sleep start");
    Test_Check(Sys_ThreadJoin(thread) == 0, "the thread ends");
    SDL_DestroySemaphore(waiting);
    SDL_DestroySemaphore(fake.asked);
    fake.asked = nullptr;
    fake.on = false;
    Sys_WakeReset();
    Sys_TeeStderr(NULL);
    Sys_TeeStderr("");
    Test_Check(!Sys_Traced(), "no debugger holds the test");
}

static void video_variables(Run *run) {
    static const char *const values[] = {NULL, "", ":0", "offscreen", "offscreenx", "x11"};
    enum { VALUES = sizeof values / sizeof *values };
    for (size_t d = 0; d < VALUES; ++d) {
        Test_Env("SDL_VIDEODRIVER", values[d]);
        for (size_t x = 0; x < 3; ++x) {
            Test_Env("DISPLAY", values[x]);
            for (size_t w = 0; w < 3; ++w) {
                Test_Env("WAYLAND_DISPLAY", values[w]);
                Digest_Number(run, Sys_VideoDriverOffscreen());
                Digest_Number(run, Sys_CrashDetectHeadless());
            }
        }
    }
    Test_Env("SDL_VIDEODRIVER", NULL);
    Test_Env("DISPLAY", NULL);
    Test_Env("WAYLAND_DISPLAY", NULL);
}

static void digest_options(Run *run, const SysOptions *options) {
    Digest_Text(run, options->rom);
    Digest_Text(run, options->user_dir);
    Digest_Number(run, options->portable);
    Digest_Number(run, options->quit);
    Digest_Number(run, options->version);
    Digest_Number(run, options->help);
    Digest_Number(run, options->demo);
    Digest_Number(run, options->demo_count);
    for (size_t i = 0; i < options->demo_count; ++i)
        Digest_Text(run, options->demo_args[i]);
    Digest_Number(run, options->item_count);
    for (size_t i = 0; i < options->item_count; ++i) {
        Digest_Number(run, options->items[i].exec);
        Digest_Text(run, options->items[i].name);
        Digest_Text(run, options->items[i].value);
    }
}

static void command_lines(Run *run) {
    static char *lines[][8] = {
        {"mw"},
        {"mw", "--rom", "a.z64", "--user-dir=u", "--portable", "+quit"},
        {"mw", "--rom=a.z64", "--user-dir", "u", "--version", "--help", "-h"},
        {"mw", "+set", "name", "", "+exec", "a.cfg"},
        {"mw", "+demo"},
        {"mw", "+demo", "4", "2", "arena", "mode", "+quit"},
        {"mw", "+demo", "1", "2", "3", "4", "5"},
        {"mw", "+demo", "+demo"},
        {"mw", "+set", "name"},
        {"mw", "+exec"},
        {"mw", "--rom"},
        {"mw", "--rom="},
        {"mw", "--user-dir="},
        {"mw", "stray"},
        {"mw", "--unknown"},
        {"mw", ""},
    };
    static const size_t capacities[] = {0, 1, 16, 256};
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i) {
        int argc = 0;
        while (argc < 8 && lines[i][argc])
            ++argc;
        for (size_t c = 0; c < sizeof capacities / sizeof *capacities; ++c) {
            char error[256];
            memset(error, run->poison, sizeof error);
            SysOptions options;
            memset(&options, run->poison, sizeof options);
            const bool parsed = Sys_OptionsParse(argc, lines[i], &options, error, capacities[c]);
            Digest_Number(run, parsed);
            digest_options(run, &options);
            if (!parsed && capacities[c])
                Digest_Text(run, error);
            else
                Test_Check((unsigned char)error[0] == run->poison, "no refusal text is written");
        }
    }
}

void Scenario_Wake(Run *run) {
    wake_lifecycle(run);
    sleeps(run);
    video_variables(run);
    command_lines(run);
    SDL_Quit();
}
