/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pacing math of the frame loop (sys/sys_frame.h), its frame statistics (sys/sys_perf.h), the
 * authored cadence and the prewarm pace at 37, 60, 144 and 984 Hz, on a faked clock so every number
 * is exact. The fakes are linked over the real calls with --wrap. */
#include "../test_text.h"
#include "det_support.h"
#include "motech/interp.h"
#include "motech/status.h"
#include "sys/sys_frame.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_perf.h"
#include "motech/gpu_prewarm.h"
#include "sys/sys_public.h"

#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

enum { FRAMES = 64, LATE_FRAME = 20, AUTHORED = 30 };

static const unsigned rates[] = {37, 60, 144, 984};
enum { RATES = sizeof rates / sizeof rates[0] };

static uint64_t now_ns;
static uint64_t slots[FRAMES];
static uint64_t late_now;
static size_t slot_count;
static unsigned frames;
static unsigned cap;
static double step_seconds;
static uint64_t late_ns;
static int poison;

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here
 * is reserved. */
#define FAKE(type, symbol, ...)                                                                    \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol);                                    \
    type fake_##symbol(__VA_ARGS__)

FAKE(uint64_t, Sys_Nanoseconds, void) {
    return now_ns;
}
FAKE(void, Sys_SleepUntil, uint64_t deadline_ns) {
    if (slot_count < FRAMES)
        slots[slot_count++] = deadline_ns;
    if (deadline_ns > now_ns)
        now_ns = deadline_ns;
}
FAKE(bool, Sys_Init, const Sys_Config *config) {
    return config != nullptr;
}
FAKE(void, Sys_Shutdown, void) {}
FAKE(bool, Sys_GetDisplayInfo, Sys_DisplayInfo *info) {
    memset(info, poison, sizeof *info); /* an answer of false leaves nothing the loop may read */
    return false;
}
FAKE(bool, Sys_GetTopology, Sys_MonitorInfo *monitors, size_t capacity, size_t *count,
     char *renderer, size_t renderer_size, char *adapter, size_t adapter_size) {
    (void)monitors, (void)capacity, (void)count, (void)renderer, (void)renderer_size, (void)adapter,
        (void)adapter_size;
    return false;
}
FAKE(bool, Sys_PollInput, Sys_Input *input) {
    memset(input, poison, sizeof *input);
    return false;
}
FAKE(bool, Sys_WakeRequested, void) {
    return false;
}
FAKE(void, Sys_CrashSetActivity, const char *activity) {
    (void)activity;
}
FAKE(void, Sys_CrashSetGraphics, const char *driver, const char *renderer) {
    (void)driver, (void)renderer;
}
FAKE(void, Sys_CrashFrame, void) {}
FAKE(bool, SysLive_ReadDisplay, const MoTechCvarRegistry *cvars, SysDisplay *out) {
    (void)cvars;
    *out = (SysDisplay){.width = 1337, .height = 777};
    return true;
}
FAKE(bool, SysLive_ReadPresentation, const MoTechCvarRegistry *cvars, SysPresentation *out) {
    (void)cvars;
    *out = (SysPresentation){.unlock = true, .cap_policy = SYS_CAP_FIXED, .cap_hz = cap};
    return true;
}
FAKE(int, Sys_CvarInt, const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry, (void)name, (void)value;
    return MOTECH_ERR_NOT_FOUND;
}
FAKE(MoTechCvarRegistry *, motech_engine_cvars, MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
FAKE(double, motech_engine_fixed_dt, const MoTechEngine *engine) {
    (void)engine;
    return step_seconds;
}
FAKE(double, motech_engine_alpha, const MoTechEngine *engine) {
    (void)engine;
    return 0.0;
}
FAKE(int, motech_engine_pump_input, MoTechEngine *engine) {
    (void)engine;
    return MOTECH_OK;
}

/* One frame of work, one tick. The late one takes longer than its slot. */
static int fake_frame(void) {
    if (++frames == LATE_FRAME) {
        now_ns += late_ns;
        late_now = now_ns;
    }
    if (frames == FRAMES)
        Sys_FrameRequestQuit();
    return 1;
}
FAKE(int, motech_engine_set_picture_period, MoTechEngine *engine, double period_ns) {
    (void)engine;
    Test_Check(period_ns >= 0.0, "the loop names a period");
    return MOTECH_OK;
}
FAKE(int, motech_engine_frame, MoTechEngine *engine) {
    (void)engine;
    return fake_frame();
}
FAKE(int, motech_engine_advance, MoTechEngine *engine, double dt) {
    (void)engine, (void)dt;
    return fake_frame();
}

static bool lockstep_on(void) {
    return true;
}

/* Runs the loop at one rate, checks every slot it slept to against integer math and digests them.
 */
static uint64_t run_loop(unsigned hz, bool lockstep) {
    static char engine_stand_in;
    MoTechEngine *engine = (MoTechEngine *)&engine_stand_in; /* only handed to the fakes */
    const uint64_t period = UINT64_C(1000000000) / hz;
    now_ns = UINT64_C(5000000000);
    memset(slots, poison, sizeof slots);
    slot_count = 0;
    frames = 0;
    late_ns = period * 3u;
    cap = lockstep ? 2u : hz;
    step_seconds = 1.0 / (lockstep ? (double)hz : 60.0);
    const SysFrameHooks locked = {.lockstep = lockstep_on};
    Sys_FrameHooksSet(lockstep ? &locked : nullptr);
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK, "the loop opens");
    const uint64_t start = now_ns;
    Test_Check(Sys_FrameRun(engine) == MOTECH_OK, "the loop ends on the quit");
    Test_Check(frames == FRAMES && slot_count == FRAMES, "one slot a picture");
    uint64_t expected = start;
    for (size_t i = 0; i < FRAMES; ++i) {
        expected = i == LATE_FRAME - 1 ? late_now : expected + period;
        Test_Check(slots[i] == expected,
                   "fixed step slots, a late picture shown at once with no catch up");
    }
    Sys_FrameClose();
    Sys_FrameHooksSet(nullptr);
    return det_digest(DET_DIGEST_SEED, slots, sizeof slots);
}

static void frame_loop_slots(void) {
    for (size_t i = 0; i < RATES; ++i) {
        for (int lockstep = 0; lockstep < 2; ++lockstep) {
            poison = DET_POISON_A;
            const uint64_t first = run_loop(rates[i], lockstep != 0);
            poison = DET_POISON_B;
            Test_Check(run_loop(rates[i], lockstep != 0) == first,
                       "the slots do not depend on old memory");
        }
    }
}

/* The authored 30 Hz frames due follow the tick count alone, whole and without drift. */
static void authored_cadence(void) {
    for (size_t i = 0; i < RATES; ++i) {
        const uint64_t hz = rates[i];
        uint64_t shown = 0;
        for (uint64_t tick = 1; tick <= 4u * hz; ++tick) {
            uint64_t due = UINT64_MAX;
            Test_Check(motech_interp_cadence_due((double)hz, (double)AUTHORED, tick, shown, &due) ==
                           MOTECH_OK,
                       "the cadence accepts the tick");
            shown += due;
            Test_Check(shown == tick * AUTHORED / hz,
                       "frames due are the whole part of ticks times 30 over the rate");
        }
        Test_Check(shown == UINT64_C(4) * AUTHORED,
                   "four seconds of ticks are 120 authored frames");
    }
}

static void prewarm_pace(void) {
    static const uint32_t batch[RATES] = {1, 2, 5, 39}; /* 40 ms of states at one state a period */
    for (size_t i = 0; i < RATES; ++i) {
        const uint64_t period = UINT64_C(1000000000) / rates[i];
        Test_Check(motech_gpu_prewarm_batch(MOTECH_GPU_PREWARM_STEP_NS, period, 1, 1000) == batch[i],
                   "the batch of a step");
        Test_Check(motech_gpu_prewarm_batch(MOTECH_GPU_PREWARM_STEP_NS, period * 8u, 8, 1000) == batch[i],
                   "the batch follows the time per state");
        const uint64_t slots_in_budget = MOTECH_GPU_PREWARM_BUDGET_NS / period;
        Test_Check(
            !motech_gpu_prewarm_spent(period * slots_in_budget - 1u, 0, MOTECH_GPU_PREWARM_BUDGET_NS),
            "inside the budget");
        Test_Check(motech_gpu_prewarm_spent(MOTECH_GPU_PREWARM_BUDGET_NS, 0, MOTECH_GPU_PREWARM_BUDGET_NS),
                   "the budget ends");
    }
    Test_Check(motech_gpu_prewarm_batch(MOTECH_GPU_PREWARM_STEP_NS, 1, 1, 0) == 0, "nothing remains");
    Test_Check(motech_gpu_prewarm_batch(MOTECH_GPU_PREWARM_STEP_NS, 0, 1, 9) == 9,
               "no time taken carries the rest");
    Test_Check(motech_gpu_prewarm_batch(MOTECH_GPU_PREWARM_STEP_NS, 1, 0, 9) == 1, "a first frame carries one");
}

/* Feeds frames until the second closes and returns the statistics of its line, without the memory
 * of this process. */
static void second_of_frames(uint64_t *clock, uint64_t period, uint64_t first_frame, char *line,
                             size_t size) {
    FILE *capture = tmpfile();
    Test_Check(capture != nullptr, "a capture file opens");
    Test_Flush(stderr);
    const int saved = dup(STDERR_FILENO);
    Test_Check(saved >= 0 && dup2(fileno(capture), STDERR_FILENO) >= 0, "stderr is captured");
    const uint64_t start = *clock;
    uint64_t step = first_frame;
    while (*clock - start < UINT64_C(1000000000)) {
        *clock += step;
        step = period;
        Sys_PerfFrame(*clock);
    }
    Test_Flush(stderr);
    const bool restored = dup2(saved, STDERR_FILENO) >= 0;
    (void)close(saved);
    Test_Check(restored, "stderr is restored");
    Test_Check(fseek(capture, 0, SEEK_SET) == 0 && fgets(line, (int)size, capture) != nullptr,
               "one line a second");
    char more[8];
    Test_Check(fgets(more, sizeof more, capture) == nullptr, "no second line");
    Test_Close(capture);
    char *memory = strstr(line, " rss_mib=");
    Test_Check(memory != nullptr, "the line ends with the memory");
    *memory = '\0';
}

static void frame_statistics(int fill) {
    static const char *const uniform[RATES] = {
        "perf: t=1 pictures=38 fps=37.0 ms_avg=27.03 ms_p99=27.03 ms_max=27.03 passes=3.0 "
        "batches=5.0 vertices=7 "
        "indices=11",
        "perf: t=1 pictures=61 fps=60.0 ms_avg=16.67 ms_p99=16.67 ms_max=16.67 passes=3.0 "
        "batches=5.0 vertices=7 "
        "indices=11",
        "perf: t=1 pictures=145 fps=144.0 ms_avg=6.94 ms_p99=6.94 ms_max=6.94 passes=3.0 "
        "batches=5.0 vertices=7 "
        "indices=11",
        "perf: t=1 pictures=985 fps=984.0 ms_avg=1.02 ms_p99=1.02 ms_max=1.02 passes=3.0 "
        "batches=5.0 vertices=7 "
        "indices=11"};
    char line[512];
    for (size_t i = 0; i < RATES; ++i) {
        const uint64_t period = UINT64_C(1000000000) / rates[i];
        SysPerfPicture picture;
        memset(&picture, fill, sizeof picture);
        picture = (SysPerfPicture){.passes = 3, .batches = 5, .vertices = 7, .indices = 11};
        det_scribble_heap(fill);
        Sys_PerfSet(true);
        uint64_t clock = UINT64_C(7000000000);
        Sys_PerfFrame(clock); /* primes the second */
        Sys_PerfNotePicture(&picture);
        memset(line, fill, sizeof line);
        second_of_frames(&clock, period, period, line, sizeof line);
        Test_Check(strcmp(line, uniform[i]) == 0, "the statistics of an even second");
        if (rates[i] == 60) {
            /* One picture of half a second: it is the worst, and it stays out of the 99th
             * percentile. */
            second_of_frames(&clock, period, UINT64_C(500000000), line, sizeof line);
            Test_Check(
                strcmp(line,
                       "perf: t=2 pictures=32 fps=31.5 ms_avg=31.77 ms_p99=16.67 ms_max=500.00 "
                       "passes=0.0 batches=0.0 vertices=0 indices=0") == 0,
                "the statistics of a second with a hitch");
        }
        Sys_PerfSet(false);
        Test_Check(!Sys_PerfEnabled(), "the log stops");
    }
}

int main(void) {
    frame_loop_slots();
    authored_cadence();
    prewarm_pace();
    frame_statistics(DET_POISON_A);
    frame_statistics(DET_POISON_B);
    return 0;
}
