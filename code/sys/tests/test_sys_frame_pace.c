/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pacing of the frame loop (sys/sys_frame.h) from 60 Hz to 2000 Hz, and at 984 Hz and 37 Hz, over a faked clock and
 * engine: each picture gets its own slot one period after the last, a late picture is shown at once without a catch up
 * burst, a wait under a millisecond stays under one, and the loop's calls refuse what they cannot take. The fakes are
 * linked over the real calls with --wrap. */
#include "motech/status.h"
#include "sys/sys_frame.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_process.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include <stdint.h>

enum { FRAMES = 40, LATE_FRAME = 20 };

static uint64_t now_ns;
static uint64_t slots[FRAMES + 1];
static uint64_t late_now;
static size_t slot_count;
static unsigned frames;
static unsigned cap;
static double step_seconds;
static uint64_t late_ns;
static unsigned display_queries;
static unsigned paused_polls;

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here is reserved. */
#define FAKE(type, symbol, ...)                                  \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol); \
    type fake_##symbol(__VA_ARGS__)

FAKE(uint64_t, Sys_Nanoseconds, void) {
    return now_ns;
}
FAKE(void, Sys_SleepUntil, uint64_t deadline_ns) {
    if (slot_count < FRAMES + 1)
        slots[slot_count++] = deadline_ns;
    if (deadline_ns > now_ns)
        now_ns = deadline_ns;
}
FAKE(bool, Sys_Init, const Sys_Config *config) {
    return config != nullptr;
}
FAKE(bool, Sys_SetRenderAspect, int choice) {
    return choice == 0;
}
FAKE(void, Sys_Shutdown, void) {
}
FAKE(bool, Sys_GetDisplayInfo, Sys_DisplayInfo *info) {
    (void)info;
    ++display_queries;
    return false;
}
FAKE(bool, Sys_VideoPaused, void) {
    if (paused_polls == 0)
        return false;
    --paused_polls;
    return true;
}
FAKE(bool, Sys_GetTopology, Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer,
     size_t renderer_size, char *adapter, size_t adapter_size) {
    (void)monitors, (void)capacity, (void)count, (void)renderer, (void)renderer_size, (void)adapter, (void)adapter_size;
    return false;
}
FAKE(bool, Sys_PollInput, Sys_Input *input) {
    (void)input;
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
FAKE(void, Sys_CrashFrame, void) {
}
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

/* One frame of work. The late one takes longer than its slot. */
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

/* Runs the loop at one rate and checks every slot it slept to. */
static void run_at(unsigned hz, bool lockstep) {
    MoTechEngine *engine = (MoTechEngine *)&now_ns; /* only handed to the fakes */
    const uint64_t period = UINT64_C(1000000000) / hz;
    now_ns = UINT64_C(5000000000);
    slot_count = 0;
    frames = 0;
    late_ns = period * 3u;
    cap = lockstep ? 2u : hz;
    step_seconds = 1.0 / (lockstep ? (double)hz : 60.0);
    Sys_FrameHooksSet(lockstep ? &(SysFrameHooks){.lockstep = lockstep_on} : nullptr);
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK, "the loop opens");
    const uint64_t start = now_ns;
    display_queries = 0;
    Test_Check(Sys_FrameRun(engine) == MOTECH_OK, "the loop ends on the quit");
    Test_Check(display_queries == 0, "no frame asks the display anything, since the question can wait for the compositor");
    Test_Check(frames == FRAMES && slot_count == FRAMES, "one slot a picture");
    Test_Check(slots[0] == start + period, "the first slot is one period out");
    for (size_t i = 1; i < slot_count; ++i) {
        if (i == LATE_FRAME - 1)
            Test_Check(slots[i] == late_now, "a late picture is shown at once");
        else
            Test_Check(slots[i] == slots[i - 1] + period, "slots are one period apart");
    }
    Sys_FrameClose();
}

/* A wait of one picture at a rate: no slice of it is empty or longer than 1 ms, and the slices end on the deadline. */
static void sleep_slices(unsigned hz) {
    const uint64_t period = UINT64_C(1000000000) / hz, deadline = UINT64_C(5000000000) + period;
    uint64_t at = UINT64_C(5000000000), slice;
    unsigned slices = 0;
    while ((slice = Sys_SleepSlice(at, deadline)) != 0u && slices <= 1000u) {
        Test_Check(slice <= UINT64_C(1000000) && slice <= deadline - at, "a slice never passes 1 ms or the deadline");
        at += slice;
        slices++;
    }
    Test_Check(at == deadline, "the slices end on the deadline");
    Test_Check(Sys_SleepSlice(deadline + 1u, deadline) == 0u, "a deadline behind takes no slice");
}

/* A paused window draws nothing and polls slowly. The loop draws again when the pause ends. */
static void run_paused(void) {
    enum { POLLS = 5 };
    MoTechEngine *engine = (MoTechEngine *)&now_ns; /* only handed to the fakes */
    now_ns = UINT64_C(5000000000);
    slot_count = 0;
    frames = 0;
    late_ns = 0;
    cap = 984;
    step_seconds = 1.0 / 60.0;
    Sys_FrameHooksSet(nullptr);
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK, "the loop opens");
    paused_polls = POLLS;
    Test_Check(Sys_FrameRun(engine) == MOTECH_OK, "the loop ends on the quit");
    Test_Check(paused_polls == 0 && frames == FRAMES, "every picture is drawn after the pause");
    for (size_t i = 1; i < POLLS; ++i)
        Test_Check(slots[i] - slots[i - 1] == UINT64_C(50000000), "a paused loop polls every 50 ms");
    Sys_FrameClose();
}

int main(void) {
    run_paused();
    static const unsigned rates[] = {60, 144, 240, 500, 1000, 2000};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        run_at(rates[i], false);
        run_at(rates[i], true);
        sleep_slices(rates[i]);
    }
    Test_Check(Sys_SleepSlice(0u, UINT64_C(500000)) == UINT64_C(500000), "a 2000 Hz picture waits half a millisecond");
    run_at(984, false);
    run_at(37, false);
    run_at(984, true);
    run_at(37, true);
    Sys_FrameHooksSet(nullptr);

    char error[64] = "";
    SysDisplay display = {.width = 419, .height = 1999};
    SysDisplay got;
    SysPresentation present = {0};
    SysPresentation applied;
    SysFrameCaps caps;
    Test_Check(!Sys_FrameDisplayApply(&display, &got, error, sizeof error) && error[0], "a closed window takes no display");
    Test_Check(!Sys_FramePresentationApply(&present, &applied, error, sizeof error), "nor a presentation");
    Test_Check(!Sys_FrameCaps(&caps) && !Sys_FrameCaps(nullptr), "nor answers capabilities");
    Test_Check(Sys_FrameOpen(nullptr, true) == MOTECH_ERR_CONTRACT && Sys_FrameRun(nullptr) == MOTECH_ERR_CONTRACT,
               "no engine is refused");

    cap = 984;
    Test_Check(Sys_FrameOpen((MoTechEngine *)&now_ns, true) == MOTECH_OK, "opens again");
    Test_Check(!Sys_FrameDisplayApply(nullptr, &got, error, sizeof error) &&
                   !Sys_FramePresentationApply(nullptr, &applied, error, sizeof error),
               "a missing request is refused");
    present = (SysPresentation){.unlock = true, .cap_policy = SYS_CAP_FIXED, .cap_hz = 1};
    Test_Check(!Sys_FramePresentationApply(&present, &applied, error, sizeof error) &&
                   Sys_FramePresentation().cap_hz == 984,
               "a cap under the range keeps the one in force");
    display.mode = SYS_FRAME_FULLSCREEN + 1;
    Test_Check(!Sys_FrameDisplayApply(&display, &got, error, sizeof error), "a mode that does not exist is refused");
    Sys_FrameClose();
    return 0;
}
