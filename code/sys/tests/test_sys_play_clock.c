/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a load does to the pictures after it. The frame loop, the clock of the engine (sys/sys_play_clock.h) and the MoTech
 * engine are the real ones, and the display, the time and the game are faked. A tick loads for a while and starts a camera,
 * as a flyover and the arena bay of a menu do. The camera must then run at the speed of the pictures from the first one on.
 * A picture that is slow and loads nothing is still caught up, except a hitch of a menu, which is left out so that what a
 * click starts behind it is seen from its first step. */
#include "motech/engine.h"
#include "motech/plugin.h"
#include "motech/status.h"
#include "sys/sys_frame.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_play_clock.h"
#include "sys/sys_process.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include <stdint.h>
#include <stdio.h>

enum { TICK_HZ = 60, TICKS_MAX = 8, STALL_TICK = 90, UNCAPPED_WORK_NS = 2000000 };

static struct {
    uint64_t now_ns;
    uint64_t stall_ns;   /* what the stalled tick takes */
    bool loads;          /* it takes that for a load */
    bool menu;           /* every picture is a menu */
    unsigned cap;        /* pictures a second, 0 for no cap */
    unsigned ticks;      /* run so far */
    unsigned pictures;   /* shown since the stalled one */
    unsigned wanted;     /* how many of those the run shows */
    unsigned before;     /* the ticks run when the last picture was shown */
    unsigned first;      /* the ticks of the picture after the stalled one */
    unsigned most;       /* the most ticks of one picture after the stalled one */
    unsigned after;      /* the ticks of all of them */
    uint64_t stalled_at; /* when the stalled picture was made */
    bool stalled;        /* the last tick was the stalled one */
    double seconds;      /* the clock of the engine when the game last drew */
    const MoTechHost *host;
} s;

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here is reserved. */
#define FAKE(type, symbol, ...)                                  \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol); \
    type fake_##symbol(__VA_ARGS__)

FAKE(uint64_t, Sys_Nanoseconds, void) {
    return s.now_ns;
}
FAKE(void, Sys_SleepUntil, uint64_t deadline_ns) {
    if (deadline_ns > s.now_ns)
        s.now_ns = deadline_ns;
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
    return false;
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
FAKE(bool, Sys_VideoPaused, void) {
    return false;
}
FAKE(bool, Sys_WakeRequested, void) {
    return false;
}
FAKE(bool, SysLive_ReadDisplay, const MoTechCvarRegistry *cvars, SysDisplay *out) {
    (void)cvars;
    *out = (SysDisplay){.width = 640, .height = 480};
    return true;
}
FAKE(bool, SysLive_ReadPresentation, const MoTechCvarRegistry *cvars, SysPresentation *out) {
    (void)cvars;
    *out = (SysPresentation){.unlock = true, .cap_policy = s.cap != 0 ? SYS_CAP_FIXED : SYS_CAP_MAX, .cap_hz = s.cap};
    return true;
}

static int mod_init(void *self, const MoTechHost *host) {
    (void)self;
    s.host = host;
    return MOTECH_OK;
}
static void mod_shutdown(void *self) {
    (void)self;
}
static void mod_tick(void *self, double fixed_dt) {
    (void)self, (void)fixed_dt;
    if (++s.ticks == STALL_TICK) {
        s.now_ns += s.stall_ns;
        s.stalled = true;
    }
}
static void mod_render(void *self, double alpha) {
    (void)self, (void)alpha;
    const double seconds = s.host->clock(s.host);
    Test_Check(seconds >= s.seconds, "the clock never goes back, or the game stops at the picture after a load");
    s.seconds = seconds;
    s.now_ns += s.cap != 0 ? 0 : UNCAPPED_WORK_NS;
}
static void mod_input(void *self, const MoTechInputEvent *event) {
    (void)self, (void)event;
}
static void mod_reseed(void *self, uint64_t seed) {
    (void)self, (void)seed;
}
static int mod_state(void *self, MoTechStateSet *out) {
    (void)self;
    *out = (MoTechStateSet){0};
    return MOTECH_OK;
}
static void mod_event(void *self, const MoTechTickEvent *event) {
    (void)self, (void)event;
}

#define TABLE_HEADER(type) {(uint32_t)sizeof(type), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR}
static const MoTechGameModApi mod_api = {.table = TABLE_HEADER(MoTechGameModApi),
                                         .self = &s,
                                         .init = mod_init,
                                         .shutdown = mod_shutdown,
                                         .tick = mod_tick,
                                         .render = mod_render,
                                         .on_input = mod_input,
                                         .reseed = mod_reseed,
                                         .state = mod_state,
                                         .on_event = mod_event};

/* Counts the ticks of each picture, and tells the clock of the load as the program root does. */
static void picture(int interpolated) {
    (void)interpolated;
    const unsigned ticks = s.ticks - s.before;
    s.before = s.ticks;
    if (s.menu)
        Sys_PlayClockMenu();
    if (s.stalled) {
        s.stalled = false;
        s.stalled_at = s.now_ns;
        if (s.loads)
            Sys_PlayClockLoaded();
        return;
    }
    if (s.stalled_at == 0)
        return;
    if (s.pictures++ == 0)
        s.first = ticks;
    s.most = ticks > s.most ? ticks : s.most;
    s.after += ticks;
    if (s.pictures == s.wanted)
        Sys_FrameRequestQuit();
}

/* Runs the loop past one stalled tick and for half a second more. */
static void run(unsigned cap, unsigned stall_ms, bool loads, bool menu) {
    const uint64_t start = s.now_ns != 0 ? s.now_ns : UINT64_C(5000000000);
    s = (typeof(s)){.now_ns = start, .stall_ns = stall_ms * UINT64_C(1000000), .loads = loads, .menu = menu, .cap = cap};
    s.wanted = cap != 0 ? cap / 2u : 500000000u / UNCAPPED_WORK_NS;
    const MoTechEngineConfig config = {.table = TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = {.ticks = TICK_HZ, .period_ns = MOTECH_NS_PER_SECOND},
                                       .max_steps_per_frame = TICKS_MAX,
                                       .clock = Sys_PlaySeconds,
                                       .fs = motech_fs_host()};
    const MoTechPluginInfo mod = {.table = TABLE_HEADER(MoTechPluginInfo),
                                  .kind = MOTECH_PLUGIN_GAMEMOD,
                                  .api_size = sizeof mod_api,
                                  .name = "play_clock",
                                  .api = &mod_api};
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine != nullptr && motech_engine_register_plugin(engine, &mod) == MOTECH_OK &&
                   motech_engine_boot(engine) == MOTECH_OK,
               "the engine boots");
    Sys_FrameHooksSet(&(SysFrameHooks){.picture = picture});
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK && Sys_FrameRun(engine) == MOTECH_OK, "the loop runs");
    Sys_FrameClose();
    Sys_FrameHooksSet(nullptr);
    motech_engine_shutdown(engine);
    motech_engine_destroy(engine);
    (void)printf("%4u Hz, %4u ms %s%s: %u ticks in the next picture, at most %u, %u in the half second after\n", cap, stall_ms,
                 loads ? "load" : "slow", menu ? " menu" : "", s.first, s.most, s.after);
}

int main(void) {
    static const unsigned caps[] = {60, 120, 144, 240, 0}, loads_ms[] = {60, 120, 250, 1000};
    const unsigned half_second = TICK_HZ / 2;
    for (size_t c = 0; c < sizeof caps / sizeof *caps; ++c) {
        for (size_t l = 0; l < sizeof loads_ms / sizeof *loads_ms; ++l) {
            run(caps[c], loads_ms[l], true, false);
            Test_Check(s.first <= 1, "the picture after a load runs no tick of the load");
            Test_Check(s.most <= 1, "no later picture catches the load up");
            Test_Check(s.after + 1 >= half_second && s.after <= half_second + 1, "the half second after a load is as long as any");
        }
    }
    run(60, 50, false, false);
    Test_Check(s.first >= 3, "a slow picture that loads nothing is caught up");
    run(60, 1000, false, false);
    Test_Check(s.first == TICKS_MAX, "up to the most ticks of one picture");
    static const unsigned hitches_ms[] = {67, 83, 100, 133, 1000};
    for (size_t c = 0; c < sizeof caps / sizeof *caps; ++c) {
        for (size_t h = 0; h < sizeof hitches_ms / sizeof *hitches_ms; ++h) {
            run(caps[c], hitches_ms[h], false, true);
            Test_Check(s.first <= 1, "the picture after a hitch of a menu runs no tick of the hitch");
            Test_Check(s.most <= 1, "no later picture of the menu catches the hitch up");
        }
    }
    run(60, 40, false, true);
    Test_Check(s.first >= 2, "a menu that is merely slow is caught up");
    return 0;
}
