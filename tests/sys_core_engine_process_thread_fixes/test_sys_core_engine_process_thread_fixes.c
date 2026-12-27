/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Lifecycle edge cases of the platform, engine binding, process and thread modules. A failed check
 * is counted and the run goes on, so one run names every fault. */
#include "sys/sys_engine.h"
#include "sys/sys_process.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"

#include <SDL3/SDL.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

static void check(bool condition, const char *description) {
    if (condition)
        return;
    (void)fprintf(stderr, "FAIL: %s\n", description);
    ++failures;
}

/* The faked tick source: no timer thread runs, the test calls the callback itself. */
static SDL_NSTimerCallback tick_callback;
static void *tick_user;
static uint64_t tick_interval;
static bool tick_destroyed;
static int tick_signals, late_signals;

SDL_TimerID fake_add_timer(Uint64 interval, SDL_NSTimerCallback callback,
                           void *user) __asm__("__wrap_SDL_AddTimerNS");
SDL_TimerID fake_add_timer(Uint64 interval, SDL_NSTimerCallback callback, void *user) {
    tick_interval = interval;
    tick_callback = callback;
    tick_user = user;
    tick_destroyed = false;
    return 1;
}

bool fake_remove_timer(SDL_TimerID id) __asm__("__wrap_SDL_RemoveTimer");
bool fake_remove_timer(SDL_TimerID id) {
    (void)id;
    return true;
}

void real_signal(SDL_Semaphore *semaphore) __asm__("__real_SDL_SignalSemaphore");
void fake_signal(SDL_Semaphore *semaphore) __asm__("__wrap_SDL_SignalSemaphore");
void fake_signal(SDL_Semaphore *semaphore) {
    if (semaphore == tick_user) {
        if (tick_destroyed) {
            ++late_signals;
            return;
        }
        ++tick_signals;
    }
    real_signal(semaphore);
}

void real_destroy(SDL_Semaphore *semaphore) __asm__("__real_SDL_DestroySemaphore");
void fake_destroy(SDL_Semaphore *semaphore) __asm__("__wrap_SDL_DestroySemaphore");
void fake_destroy(SDL_Semaphore *semaphore) {
    if (semaphore == tick_user)
        tick_destroyed = true;
    real_destroy(semaphore);
}

/* While a timed wait is tested both clocks read this number, and a wait moves it on and returns at
 * once. The first wait ends early with no signal, just past a millisecond boundary. The later ones
 * run out their time. */
static struct {
    bool on;
    uint64_t now_ns;
    int waits;
} fake_clock;

uint64_t real_ticks_ns(void) __asm__("__real_SDL_GetTicksNS");
uint64_t fake_ticks_ns(void) __asm__("__wrap_SDL_GetTicksNS");
uint64_t fake_ticks_ns(void) {
    return fake_clock.on ? fake_clock.now_ns : real_ticks_ns();
}

uint64_t real_ticks_ms(void) __asm__("__real_SDL_GetTicks");
uint64_t fake_ticks_ms(void) __asm__("__wrap_SDL_GetTicks");
uint64_t fake_ticks_ms(void) {
    return fake_clock.on ? fake_clock.now_ns / 1000000u : real_ticks_ms();
}

bool real_wait(SDL_Condition *cond, SDL_Mutex *mutex,
               Sint32 milliseconds) __asm__("__real_SDL_WaitConditionTimeout");
bool fake_wait(SDL_Condition *cond, SDL_Mutex *mutex,
               Sint32 milliseconds) __asm__("__wrap_SDL_WaitConditionTimeout");
bool fake_wait(SDL_Condition *cond, SDL_Mutex *mutex, Sint32 milliseconds) {
    if (!fake_clock.on)
        return real_wait(cond, mutex, milliseconds);
    check(milliseconds > 0, "a timed wait has a time");
    if (fake_clock.waits++ == 0) {
        fake_clock.now_ns += 200000u;
        return true;
    }
    fake_clock.now_ns += (uint64_t)milliseconds * 1000000u;
    return false;
}

static int engine_marker, other_marker, host_marker;
static const MoTechEngine *asked;

const MoTechHost *fake_engine_host(const MoTechEngine *engine) __asm__("__wrap_motech_engine_host");
const MoTechHost *fake_engine_host(const MoTechEngine *engine) {
    asked = engine;
    return (const MoTechHost *)&host_marker;
}

static void engine_binding(void) {
    check(!Sys_Engine() && !Sys_Host(), "nothing is bound at the start");
    Sys_EngineBind(NULL);
    check(!Sys_Engine() && !Sys_Host(), "an unbind with nothing bound changes nothing");
    Sys_EngineBind((MoTechEngine *)&engine_marker);
    Sys_EngineBind((MoTechEngine *)&other_marker);
    check(Sys_Host() != NULL && asked == (const MoTechEngine *)&other_marker,
          "a rebind replaces the engine");
    Sys_EngineBind(NULL);
    check(!Sys_Engine() && !Sys_Host(), "an unbind withdraws the engine");
}

/* A child forked by the game that leaves through exit must not end the game's session log. */
static void forked_child_exit_keeps_the_log(void) {
    const int log = memfd_create("session-log", 0);
    const int console = memfd_create("console", 0);
    check(log >= 0 && console >= 0, "the memory files open");
    const pid_t game = fork();
    if (!game) {
        alarm(5);
        if (console < 0 || dup2(console, STDERR_FILENO) < 0)
            _exit(2);
        char path[64];
        (void)snprintf(path, sizeof path, "/proc/self/fd/%d", log);
        Sys_TeeStderr(path);
        (void)fputs("before the child\n", stderr);
        const pid_t child = fork();
        if (!child)
            exit(0);
        if (child < 0 || waitpid(child, NULL, 0) != child)
            _exit(2);
        /* A tee that was told to end closes its read end, which shows here as POLLERR. */
        struct pollfd reader = {.fd = STDERR_FILENO};
        (void)poll(&reader, 1, 10);
        (void)fputs("after the child\n", stderr);
        exit(0);
    }
    int status = 0;
    check(game > 0 && waitpid(game, &status, 0) == game, "the game is reaped");
    check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the game outlives its child's exit");
    char text[256] = {0};
    check(pread(log, text, sizeof text - 1, 0) > 0, "the log reads back");
    check(strcmp(text, "before the child\nafter the child\n") == 0,
          "the log holds the lines around the child's exit");
    close(log);
    close(console);
}

/* The process name is printed above TracerPid in /proc/self/status and is the caller's to choose.
 */
static void process_name_is_not_a_tracer(void) {
    char name[16] = {0};
    check(prctl(PR_GET_NAME, name) == 0, "the process name reads");
    check(prctl(PR_SET_NAME, "TracerPid:9") == 0, "the process takes a hostile name");
    check(!Sys_Traced(), "a process name is not read as a tracer");
    check(prctl(PR_SET_NAME, name) == 0, "the name is restored");
}

static void wake_descriptors(void) {
    const int spare = dup(STDOUT_FILENO);
    close(spare);
    for (int i = 0; i < 37; ++i) {
        check(Sys_WakeInstall() == 0 && Sys_WakeInstall() == 0, "a second install keeps the wake");
        const int flags = fcntl(Sys_WakeFd(), F_GETFD);
        check(flags >= 0 && ((unsigned)flags & (unsigned)FD_CLOEXEC) != 0u,
              "the wake pipe closes on exec");
        Sys_WakeReset();
        Sys_WakeReset();
    }
    const int after = dup(STDOUT_FILENO);
    check(after == spare, "install and reset leak no descriptor");
    close(after);
    Sys_SleepUntil(0);
}

static void ticks(void) {
    const Sys_Config config = {.application_id = "core-test",
                               .window_title = "Core test",
                               .width = 419,
                               .height = 37,
                               .headless = true};
    Sys_Input input;
    Sys_Shutdown();
    check(!Sys_StartTicks(984) && !Sys_WaitTick(&input), "ticks need a started platform");
    check(Sys_Init(&config), "the platform starts");
    check(!Sys_WaitTick(&input), "no wait without a tick source");
    check(!Sys_StartTicks(0) && !Sys_StartTicks(1001) && !Sys_StartTicks(UINT32_MAX),
          "bad rates are refused");

    static const uint32_t rates[] = {1, 37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        if (i && !Sys_Init(&config))
            check(false, "the platform restarts");
        check(Sys_StartTicks(rates[i]) && !Sys_StartTicks(rates[i]), "one tick source at a time");
        check(tick_interval == UINT64_C(1000000000) / rates[i],
              "the interval is one period of the rate");
        check(!Sys_WaitTick(NULL), "a wait needs somewhere to put the input");
        tick_signals = 0;
        (void)tick_callback(tick_user, 1, tick_interval);
        check(tick_signals == 1, "a tick signals the waiter, after a restart too");
        check(Sys_WaitTick(&input), "the signalled tick ends the wait");
        Sys_Shutdown();
        /* SDL does not wait for a callback it already picked when the timer is removed. */
        late_signals = 0;
        (void)tick_callback(tick_user, 1, tick_interval);
        check(late_signals == 0, "a late callback leaves the destroyed semaphore alone");
        check(!Sys_WaitTick(&input), "no wait after shutdown");
    }
}

static int answer(void *context) {
    return *(const int *)context;
}

static void thread_edges(void) {
    check(!Sys_ThreadStart(NULL, NULL, NULL), "a thread needs a body");
    int value = -37;
    Sys_Thread *thread = Sys_ThreadStart(NULL, answer, &value);
    check(thread && Sys_ThreadJoin(thread) == -37, "an unnamed thread runs and answers");
    check(Sys_ThreadJoin(NULL) == 0, "joining nothing answers 0");

    Sys_Fence fence;
    check(Sys_FenceInit(&fence, UINT64_MAX - 1), "a fence starts near the last value");
    Sys_FenceSignal(&fence, UINT64_MAX);
    Sys_FenceSignal(&fence, 0);
    check(Sys_FenceValue(&fence) == UINT64_MAX, "the last value does not wrap");
    check(Sys_FenceWaitFor(&fence, UINT64_MAX, UINT32_MAX), "a reached value needs no wait");
    Sys_FenceClose(&fence);
    Sys_FenceClose(&fence);

    check(Sys_FenceInit(&fence, 0), "a closed fence starts again");
    check(!Sys_FenceWaitFor(&fence, 1, 0), "a zero wait times out");
    /* Start a wait just short of a millisecond boundary and wake it just past the boundary, as a
     * signal of a lower value does. A millisecond clock then calls the whole time spent. */
    const uint64_t start = UINT64_C(5900000);
    fake_clock.now_ns = start;
    fake_clock.waits = 0;
    fake_clock.on = true;
    check(!Sys_FenceWaitFor(&fence, 1, 1), "an unsignalled wait times out");
    check(Sys_ThreadClock() - start >= 1000000u && fake_clock.waits == 2,
          "an early wake does not shorten a timed wait");
    fake_clock.on = false;
    Sys_FenceClose(&fence);
}

int main(void) {
    engine_binding();
    forked_child_exit_keeps_the_log();
    process_name_is_not_a_tracer();
    wake_descriptors();
    thread_edges();
    ticks();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
