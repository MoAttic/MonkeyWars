/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real Game_Tick at 30, 60, 120 and 240 steps a second: the boot, a fade out, the mode switch, the fade in and the clock
 * of a match take as long at each rate, and the still capture counts thirty frames a second of the flyover and of play. The
 * screens, the scene and the cache are stand ins. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/PAUSE_STATE.H"
#include "UTIL/HEAP.H"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern void SetTransitionTarget(GameSession *session, int target);
extern void Session_EnterPendingSessionMode(GameSession *session);
extern float g_sessionFrameMinimumFadeStep;

enum { FIRST = 0, MATCH = 13, SWITCH = 20, LIMIT = 100000 };

/* The state the flow reads and writes. */
GameSession g_gameSession;
Shared_Game g_gameSettings;
Shared_World g_world;
struct ControllerProfile g_controllerProfiles[4], g_combinedControllerProfile;
struct RumbleNodePoolView g_controllerRumblePool;
Snapshot g_controllerActorSnapshot;
s32 g_controllerSnapshotProfileValues[4];
struct Heap g_runtimeHeap;
UnitVp g_fullScreenViewports[2];
Frame *g_currentTaskFrame;
void *g_displayListCursor, *g_cinemaSequenceState, *g_colorImageBuffers[3];
double g_tickSeconds;
u32 g_renderFrameBufferCount = 2, g_gameFrameCounter, g_gameLoopFrameCount;
u8 g_controllerPresenceBits[4] = {1, 1, 1, 1};
s32 g_hudReferenceViewportWidth = 4, g_hudReferenceViewportHeight = 4;
s32 g_lightingBufferIndex, g_selectionMessageStage, g_sessionUpdateResetFlag, g_selectedLevelId;
s32 g_initialMatchStartPending;
s32 g_pakProbeRequested, g_pakRecheckRequested, g_pakRequestLatched, g_pakScanActive, g_pakUsable;
s32 g_systemBootMarkerComparison;
int g_frontendEntryState, g_gameModeTransitionFrames, g_sessionUpdateCount;
float g_frameElapsedTime, g_skyEffectProjectionMatrix[16];
f32 rwFrameBuildSeconds;
struct SessionCallbacks g_sessionCallbacks[21] = {
    [SWITCH] = {nullptr, (SessionCallback *)Session_EnterPendingSessionMode, nullptr},
};

/* The calls the test watches: the still capture, and whether a flyover runs. */
static int s_stills, s_flyover;
static float s_last_place;
void watch_frame(int flyover, float seconds, int playing, int drawn) __asm__("__wrap_Capture_FrameBuilt");
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes the game's own signature. */
void watch_frame(int flyover, float seconds, int playing, int drawn) {
    s_stills++;
    if (flyover) {
        const long place = lroundf(seconds * 30.0f);
        Test_Check(place == lroundf(s_last_place) + 1, "a flyover shows each thirtieth of its camera once");
        s_last_place = (float)place;
    }
}
int watch_sequence(void) __asm__("__wrap_Cinema_IsSequenceActive");
int watch_sequence(void) { return s_flyover; }

/* The stand ins of the calls the flow makes that no check watches. */
int UI_ScreenTop(int layer) { return -1; }
void UI_FadeBuilt(uint8_t alpha) {}
void UI_BootNoticeSet(bool shown) {}
UI_SceneStage UI_SceneNextStage(int layer) { return UI_STAGE_MOVING; }
bool UI_SceneSettled(int layer) { return false; }
bool G_FrontendActive(void) { return false; }
bool Cache_LoadAtOnce(bool at_once) { return false; }
void Onscrn_WarmFontCache(float width, float height) {}
void Hud_FitBegin(uint32_t width, uint32_t height) {}
void OnScreen_GetImageDimensions(s32 resource, s32 frame, s32 *width, s32 *height) { *width = *height = 1; }
void G_PauseStateReset(void) {}
void G_PauseReason(MoTechPauseReason reason, bool active) {}
void G_PauseWorldHold(bool held) {}
void AdvanceBootOnPress(GameSession *session) {}
void Session_ResetMode4Effects(GameSession *session) {}
void Control_ResetControllerPak(struct ControllerProfile *profile) {}
int UI_ScreenOpen(int owner) { return 0; }
int UI_ScreenClose(int owner) { return 0; }
int UI_ScreenCut(int owner, UI_CutHow how) { return 0; }
void G_ShowcaseFrame(void) {}
MoTechEngine *Sys_Engine(void) {
    static max_align_t engine[1024]; /* the option reads hand its registry on and look at nothing of it */
    return (MoTechEngine *)(void *)engine;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) { return *value = 0; }
void Player_ResetMenuPool(void *menu) {}
void Scene_UpdateAndDrawWorld(void *world) {}
void Frontend_RequestScreenMode(s32 value) {}
void Frontend_EndAttractDemo(void) {}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: fatal: %s\n", format);
    exit(EXIT_FAILURE);
}

static double host_clock(void *user) { return 0.0; }

/** What one tick rate took, in seconds. */
typedef struct {
    double boot;    /* the start to the first screen clear of its fade */
    double out;     /* the ask for a match to the mode switch: the fade out and its hold */
    double wait;    /* the mode switch to the match */
    double in;      /* the match to the end of its fade in */
    double clock;   /* the game clock of four seconds of play */
    double session; /* the session time of the same */
    double message; /* the countdown of the video mode message */
    int stills;     /* the frames of play the still capture counted in them */
    int flyover;    /* and those of a flyover as long */
} Run;

/** Ticks until the session stands in a mode and phase, and gives the seconds it took. */
static double until(int hz, int mode, int phase) {
    int ticks = 0;
    while ((g_gameSession.mode != mode || (phase >= 0 && g_gameSession.phase != phase)) && ticks < LIMIT) {
        Game_Tick(&g_gameSession, 1.0 / hz);
        ticks++;
    }
    Test_Check(ticks < LIMIT, "the session gets there");
    return (double)ticks / hz;
}

static double game_clock(void) {
    const CGameStatus *at = &g_gameSettings.counters;
    return at->m_GameTimeMinutes * 60.0 + at->m_GameTimeSeconds + at->m_GameTimeFifteenth / 15.0;
}

static Run play(int hz) {
    Run run = {0};
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    g_sessionFrameMinimumFadeStep = 0.0f; /* as resident.c ships it */
    Game_ClockBind(host_clock, nullptr);
    Game_Boot(&g_gameSession);
    run.boot = until(hz, FIRST, 0);

    SetTransitionTarget(&g_gameSession, MATCH);
    run.out = until(hz, SWITCH, -1);
    run.wait = until(hz, MATCH, -1);
    run.in = until(hz, MATCH, 0);

    const double before = game_clock(), session = g_gameSession.transitionTime;
    s_stills = 0;
    for (int tick = 0; tick < 4 * hz; tick++)
        Game_Tick(&g_gameSession, 1.0 / hz);
    run.clock = game_clock() - before;
    run.session = (g_gameSession.transitionTime - session) / 15.0;
    run.stills = s_stills;

    /* A flyover whose camera starts on any tick of an authored frame. */
    static Shared_MenuContext camera;
    camera = (Shared_MenuContext){0};
    g_cinemaSequenceState = &camera;
    Game_Tick(&g_gameSession, 1.0 / hz);
    s_flyover = 1;
    s_stills = 0;
    s_last_place = -1.0f;
    for (int tick = 0; tick < 4 * hz; tick++) {
        Game_Tick(&g_gameSession, 1.0 / hz);
        camera.time += g_frameElapsedTime * 0.06666667f;
    }
    run.flyover = s_stills;
    s_flyover = 0;

    int ticks = 0;
    for (g_selectionMessageStage = 20; g_selectionMessageStage != 0; ticks++)
        Game_Tick(&g_gameSession, 1.0 / hz);
    run.message = (double)ticks / hz;
    (void)printf("%3d steps a second: boot %.4f, fade out %.4f, switch %.4f, fade in %.4f, clock %.4f, session %.4f, message "
                 "%.4f seconds, %d stills of play and %d of a flyover\n",
                 hz, run.boot, run.out, run.wait, run.in, run.clock, run.session, run.message, run.stills, run.flyover);
    return run;
}

/** Tells whether two spans are as long to one frame of the cartridge, the longest tick there is. */
static bool as_long(double a, double b) { return fabs(a - b) <= 1.0 / 30.0 + 1e-6; }

int main(void) {
    static const int rates[] = {30, 60, 120, 240};
    const Run base = play(60);
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const Run run = play(rates[i]);
        Test_Check(as_long(run.boot, base.boot), "the boot takes as long");
        Test_Check(as_long(run.out, base.out), "a fade out takes as long");
        Test_Check(as_long(run.wait, base.wait), "a mode switch takes as long");
        Test_Check(as_long(run.in, base.in), "a fade in takes as long");
        Test_Check(as_long(run.message, base.message), "a video mode message takes as long");
        Test_Check(fabs(run.clock - 4.0) < 1e-3 && fabs(run.session - 4.0) < 1e-3, "four seconds of play are four of its clock");
        Test_Check(run.stills == 120 && run.flyover == 120, "the still capture counts thirty frames a second");
    }
    puts("rate_parity_flow: ok at 30, 60, 120 and 240 steps a second");
    return 0;
}
