/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Threads, conditions, fences, clocks, ticks and the performance log at their edges: NULL
 * arguments, zero, past and huge timeouts, the tick rates 1, 37 and 984 Hz, clocks that jump or
 * step back, and brightness that is no number. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "sys/sys_perf.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include "../test_text.h"

static int answer(void *context) {
    return *(const int *)context;
}

static void test_threads(void) {
    int values[] = {0, -1, INT_MIN, INT_MAX};
    char name[512];
    memset(name, 'n', sizeof name - 1);
    name[sizeof name - 1] = '\0';
    const char *const names[] = {NULL, "", name, "bad\xff\n"};
    for (size_t i = 0; i < 4; ++i) {
        Sys_Thread *thread = Sys_ThreadStart(names[i], answer, &values[i]);
        Test_Check(thread && Sys_ThreadJoin(thread) == values[i], "the body's answer comes back");
    }
    Test_Check(!Sys_ThreadStart("x", NULL, NULL) && Sys_ThreadJoin(NULL) == 0,
               "no body, no thread");
    Test_Check(Sys_CpuCount() >= 1, "at least one processor");
    Sys_MutexDestroy(NULL);
    Sys_CondDestroy(NULL);
}

typedef struct {
    Sys_Mutex *mutex;
    Sys_Cond *cond;
    bool flag;
} Flag;

static int raise_flag(void *context) {
    Flag *flag = context;
    Sys_MutexLock(flag->mutex);
    flag->flag = true;
    Sys_CondSignal(flag->cond);
    Sys_MutexUnlock(flag->mutex);
    return 0;
}

static void test_cond_timeouts(void) {
    Flag flag = {.mutex = Sys_MutexCreate(), .cond = Sys_CondCreate()};
    Test_Check(flag.mutex && flag.cond, "flag");
    Sys_MutexLock(flag.mutex);
    Test_Check(!Sys_CondWaitFor(flag.cond, flag.mutex, 0), "zero times out");
    Test_Check(!Sys_CondWaitFor(flag.cond, flag.mutex, 1), "one millisecond times out");
    Sys_Thread *thread = Sys_ThreadStart("flag", raise_flag, &flag);
    Test_Check(thread != NULL, "thread");
    while (!flag.flag)
        Test_Check(Sys_CondWaitFor(flag.cond, flag.mutex, UINT32_MAX),
                   "the longest wait does not wrap into an immediate timeout");
    Sys_MutexUnlock(flag.mutex);
    (void)Sys_ThreadJoin(thread);
    Sys_CondDestroy(flag.cond);
    Sys_MutexDestroy(flag.mutex);
}

static int signal_max(void *context) {
    Sys_FenceSignal(context, UINT64_MAX);
    return 0;
}

static void test_fences(void) {
    Test_Check(!Sys_FenceInit(NULL, 0), "no fence to start");
    Sys_FenceClose(NULL);
    Sys_Fence fence;
    Test_Check(Sys_FenceInit(&fence, 5), "fence");
    Test_Check(Sys_FenceWaitFor(&fence, 0, 0) && Sys_FenceWaitFor(&fence, 5, 0), "a past value");
    Sys_FenceWait(&fence, 5);
    Test_Check(!Sys_FenceWaitFor(&fence, 6, 0) && !Sys_FenceWaitFor(&fence, UINT64_MAX, 2),
               "a future value times out");
    Sys_FenceSignal(&fence, 4);
    Sys_FenceSignal(&fence, 0);
    Test_Check(Sys_FenceValue(&fence) == 5, "the value only rises");
    Sys_Thread *thread = Sys_ThreadStart("signal", signal_max, &fence);
    Test_Check(thread && Sys_FenceWaitFor(&fence, UINT64_MAX, UINT32_MAX), "the longest wait");
    (void)Sys_ThreadJoin(thread);
    Test_Check(Sys_FenceReached(&fence, UINT64_MAX), "the last value");
    Sys_FenceClose(&fence);
    Sys_FenceClose(&fence);
}

/* Feeds one second of frames at hz and returns the report the log printed for it. */
static void perf_second(unsigned hz, char *line, size_t capacity) {
    FILE *capture = tmpfile();
    const int saved = dup(STDERR_FILENO);
    Test_Check(capture && saved >= 0 && dup2(fileno(capture), STDERR_FILENO) >= 0, "capture");
    const uint64_t step = UINT64_C(1000000000) / hz;
    Sys_PerfSet(true);
    uint64_t now = 0;
    Sys_PerfFrame(now);
    do {
        now += step;
        Sys_PerfFrame(now);
    } while (now < UINT64_C(1000000000));
    Sys_PerfSet(false);
    Test_Flush(stderr);
    Test_Check(dup2(saved, STDERR_FILENO) >= 0, "restore");
    (void)close(saved);
    Test_Check(fseek(capture, 0, SEEK_SET) == 0, "read back");
    const size_t got = fread(line, 1, capacity - 1, capture);
    line[got] = '\0';
    Test_Close(capture);
}

static void test_perf_rates(void) {
    static const struct {
        unsigned hz;
        const char *pictures;
    } rates[] = {{1, " pictures=1 "}, {37, " pictures=38 "}, {984, " pictures=985 "}};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        char line[1024];
        perf_second(rates[i].hz, line, sizeof line);
        Test_Check(strstr(line, "perf: t=1 ") && strstr(line, rates[i].pictures),
                   "one line a second with every picture");
    }
}

static void test_perf_hostile(void) {
    const SysPerfPicture huge = {SIZE_MAX, SIZE_MAX, SIZE_MAX, SIZE_MAX};
    Sys_PerfSet(false);
    Sys_PerfNotePicture(&huge);
    Sys_PerfFrame(UINT64_MAX);
    Test_Check(!Sys_PerfEnabled(), "off stays off");
    Sys_PerfSet(true);
    Sys_PerfNotePicture(NULL);
    Sys_PerfNotePicture(&huge);
    Sys_PerfFrame(UINT64_MAX);
    Sys_PerfFrame(0); /* the clock stepped back */
    Sys_PerfFrame(0); /* a frame of no time */
    for (uint64_t now = 1; now <= 20000; ++now)
        Sys_PerfFrame(now); /* more frames than the sample store holds */
    Sys_PerfFrame(UINT64_MAX);
    Test_Check(Sys_PerfEnabled(), "the log survives");
    Sys_PerfSet(false);

    unsigned long long rss = 0, peak = 0;
    Test_Check(!Sys_PerfParseStatus(NULL, &rss, &peak) && !Sys_PerfParseStatus("", NULL, &peak) &&
                   !Sys_PerfParseStatus("", &rss, NULL),
               "NULL is refused");
    const char *const damaged[] = {"",
                                   "VmRSS:",
                                   "VmRSS:\n1\nVmHWM: 2",
                                   "VmRSS: -1\nVmHWM: 2",
                                   "VmRSS: 1\nVmHWM:",
                                   "VmRSS: 99999999999999999999999\nVmHWM: 2",
                                   "VmRSS: nan\nVmHWM: inf"};
    for (size_t i = 0; i < sizeof damaged / sizeof *damaged; ++i)
        Test_Check(!Sys_PerfParseStatus(damaged[i], &rss, &peak), "damaged status is refused");
    Test_Check(Sys_PerfParseStatus("VmHWM:\t18446744073709551615 kB\nVmRSS:0", &rss, &peak) &&
                   rss == 0 && peak == UINT64_MAX,
               "the lines are read in any order");
}

static void test_core_values(void) {
    const float before = Sys_GetBrightness();
    const float bad[] = {NAN, -NAN, INFINITY, -INFINITY, -1.0f, 1.0e30f};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Sys_SetBrightness(bad[i]), "a brightness that is no level is refused");
    Test_Check(Sys_GetBrightness() == before, "a refusal keeps the level");
    const Sys_TextureFilter filter = Sys_GetTextureFilter();
    Test_Check(!Sys_SetTextureFilter((Sys_TextureFilter)-1) &&
                   !Sys_SetTextureFilter((Sys_TextureFilter)INT_MAX) &&
                   Sys_GetTextureFilter() == filter,
               "an unknown filter is refused");
    Sys_Sleep(0);
    const uint64_t first = Sys_Nanoseconds();
    Test_Check(Sys_Nanoseconds() >= first && Sys_ThreadClock() >= first, "the clock only rises");
}

static void test_ticks(void) {
    char long_id[129], long_title[257];
    memset(long_id, 'a', sizeof long_id - 1);
    memset(long_title, 't', sizeof long_title - 1);
    long_id[128] = '\0';
    long_title[256] = '\0';
    const Sys_Config good = {.application_id = "sys-edges-timing",
                             .window_title = "Edges",
                             .width = 1337,
                             .height = 777,
                             .headless = true};
    Sys_Config bad[8];
    for (size_t i = 0; i < 8; ++i)
        bad[i] = good;
    bad[0].application_id = NULL;
    bad[1].application_id = "..";
    bad[2].application_id = "../up";
    bad[3].application_id = long_id;
    bad[4].window_title = "";
    bad[5].window_title = long_title;
    bad[6].width = 0;
    bad[7].height = INT_MIN;
    Test_Check(!Sys_Init(NULL), "no config");
    for (size_t i = 0; i < 8; ++i)
        Test_Check(!Sys_Init(&bad[i]), "a damaged config is refused");

    Sys_Input input;
    Sys_Shutdown();
    Test_Check(!Sys_StartTicks(37), "ticks need the platform");
    static const uint32_t rates[] = {1, 37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        Test_Check(Sys_Init(&good) && !Sys_Init(&good), "one lifetime at a time");
        Test_Check(!Sys_StartTicks(0) && !Sys_StartTicks(1001) && !Sys_StartTicks(UINT32_MAX),
                   "rates outside 1 to 1000 are refused");
        Test_Check(Sys_StartTicks(rates[i]) && !Sys_StartTicks(rates[i]), "one tick source");
        Test_Check(!Sys_WaitTick(NULL), "no output, no wait");
        /* A 1 Hz tick is a second away, so that rate only starts and stops. */
        if (rates[i] > 1)
            Test_Check(Sys_WaitTick(&input) && !input.quit, "a tick arrives");
        Sys_Shutdown();
        Sys_Shutdown();
        Test_Check(!Sys_WaitTick(&input), "shutdown ends the ticks");
    }
}

int main(void) {
    test_threads();
    test_cond_timeouts();
    test_fences();
    test_perf_rates();
    test_perf_hostile();
    test_core_values();
    test_ticks();
    return 0;
}
