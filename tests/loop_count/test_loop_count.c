/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Thirty counts of the game loop a second at every tick rate, a mode switch that lasts as long at each, and menus and
 * fades that keep their time.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "PORT/GAME_LOOP.H"
#include "TYPES.H"
#include "test_check.h"
#include "ui/ui_scene.h"

extern void UpdateFadeTransition(GameSession *session);
extern void BuildAndSubmitSessionFrame(GameSession *session);

/* The state the units read, with the values the game ships. */
GameSession g_gameSession;
struct SessionCallbacks g_sessionCallbacks[21];
Frame *g_currentTaskFrame;
s32 g_hudReferenceViewportWidth = 320, g_hudReferenceViewportHeight = 240;
s32 g_lightingBufferIndex, g_selectionMessageStage, g_gameModeTransitionFrames;
double g_tickSeconds;
u32 g_gameFrameCounter, g_gameLoopFrameCount, g_renderFrameBufferCount = 3;
f32 g_frameElapsedTime, rwFrameBuildSeconds;
f32 g_frameBuildTickScale = 9.99999997e-07f;
f32 g_sessionFrameFadeAlphaScale = 255.0f, g_sessionFrameFadeLimit = 1.0f;
f32 g_sessionFrameFadeRate = 0.1f, g_sessionFrameFastFadeRate = 0.5f, g_sessionFrameMinimumFadeStep;
f32 g_sessionFrameFadeHoldStep = 1.0f, g_sessionFrameFadeTransitionThreshold = -4.0f,
    g_sessionFrameFadeMaximum = 1.0f;

void Control_PollControllerPaks(void) {}
void Frontend_UpdateScreenMode(void) {}
/* The mode update. A frame it builds for a mode switch is a whole authored frame at any tick rate. */
void UpdateGameMode(void *session) {
    Test_Check(Game_FrameStep() == GAME_AUTHORED_STEP, "a transition frame is a whole one");
}
/* The frame build of a tick, cut down to the call that ends it. */
void UpdateFrameTiming(void *session) {
    GameSession *world = session;
    Test_Check(Game_FrameStep() == Game_StepUnits(g_tickSeconds), "a frame passes the time of its tick");
    Game_FrameBuilt(&world->ring, world->ring.current);
}
void Cache_SendCompletionMessage(s32 unused, s32 message) {}
void Hud_FrameOpen(void) {}
void Hud_FrameClose(void) {}
void Hud_FrameDiscard(void) {}
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes the game's own signature. */
void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {}
void Hud_FitBegin(uint32_t width, uint32_t height) {}
void Hud_FitEnd(void) {}
int Boot_ModeIsFramed(int mode) { return 0; }
int Boot_ModeImage(int mode) { return 0; }
void OnScreen_GetImageDimensions(s32 resource, s32 index, s32 *width, s32 *height) {}
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes the game's own signature. */
void ClearDepthRect(void *world, s32 a, s32 b, s32 c, s32 d, s32 e) {}
void UI_FadeBuilt(u8 alpha) {}
void UI_BootNoticeSet(bool shown) {}
UI_SceneStage UI_SceneNextStage(int layer) { return UI_STAGE_MOVING; }
bool UI_SceneSettled(int layer) { return false; }
int UI_SceneOwner(int layer) { return -1; }
bool Cache_LoadAtOnce(bool at_once) { return false; }
int G_PauseStartBlack(void) { return 0; }
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: fatal: %s\n", format);
    exit(EXIT_FAILURE);
}
s32 Cache_FinishResourceSlot(void) { return 0; }
void Cache_SelectResourceSlot(s32 heap, s32 slot) {}
void CCinema_UpdateSequence(void) {}
void CommitSessionInputs(void *session) {}
void Camera_UpdateViewportLayoutAndBounds(void *players) {}
void Control_TrackControllerPakChanges(void) {}
void Defs_ToggleSavedFlag(void) {}
void Geometry_InitializeModelRenderState(void) {}
void Menu_DrawCharacterPreviews(bool fighters) {}
void Menu_DrawHonorsModel(void) {}
void Menu_DrawModels(void) {}
void MatchOverlay_Clear(void) {}
void Onscrn_WarmFontCache(f32 width, f32 height) {}
void R_InterpGlobalBeginTick(void) {}
void TextLoad_ResetTextureCache(void) {}

static GameSession *const s_session = &g_gameSession;
static double s_seconds;

/* Two milliseconds pass between two reads. */
static double fakeClock(void *user) {
    const double now = s_seconds;
    s_seconds += 0.002;
    return now;
}

/* The loop counts on each thirtieth of a second of tick time at every tick rate, and every tick builds one frame. */
static void checkCadence(int hz) {
    enum { SECONDS = 4 };
    Game_LoopRestart();
    g_gameFrameCounter = g_gameLoopFrameCount = 0;
    s_session->mode = 3;
    for (int tick = 1; tick <= SECONDS * hz; tick++) {
        Game_Tick(s_session, 1.0 / hz);
        Test_Check(g_gameLoopFrameCount == (u32)(tick / (hz / (int)GAME_AUTHORED_HZ)), "a count comes each thirtieth of a second");
    }
    Test_Check(g_gameFrameCounter == (u32)(SECONDS * hz), "the ring counts a built frame for every tick");
    Test_Check(g_gameLoopFrameCount == SECONDS * GAME_AUTHORED_HZ, "thirty counts a second");
}

/* A texture that moves by the clock its frame was built with and the time since then moves evenly: at the end of a
 * tick it stands where the next tick begins, at every tick rate, also one that is no multiple of the authored rate. */
static void checkTextureClock(void) {
    static const int rates[] = {30, 31, 50, 60, 75, 100, 120, 144, 240};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        const double tick = (double)GAME_AUTHORED_HZ / rates[i];
        Game_LoopRestart();
        g_gameFrameCounter = g_gameLoopFrameCount = 0;
        s_session->mode = 3;
        for (int n = 1; n <= 2 * rates[i]; n++) {
            /* The build counts once it is drawn, so it is drawn with the count before the tick. */
            const double drawn = (double)g_gameLoopFrameCount;
            Game_Tick(s_session, 1.0 / rates[i]);
            for (int step = 0; step <= 4; step++) {
                const double alpha = step / 4.0, passed = Game_LoopPassed(alpha);
                Test_Check(passed >= 0.0 && passed <= 2.0, "at most two game frames pass over one built frame");
                Test_Check(fabs(drawn + passed - (n - 1 + alpha) * tick) < 1e-6, "the texture clock never jumps");
            }
        }
        Test_Check(Game_LoopPassed(NAN) == Game_LoopPassed(0.0) && Game_LoopPassed(9.0) == Game_LoopPassed(1.0),
                   "the alpha is held to its range");
    }
    Game_LoopRestart();
}

/* A mode switch waits two authored frames of time, wherever in one it starts, and a frame of play between two switches
 * starts the wait over. */
static void checkModeSwitch(int hz) {
    const int every = hz / (int)GAME_AUTHORED_HZ;
    for (int before = 0; before <= every; before++) {
        s_session->mode = 3;
        for (int tick = 0; tick < before; tick++) {
            Game_Tick(s_session, 1.0 / hz);
        }
        s_session->mode = 20;
        g_gameModeTransitionFrames = 0;
        int ticks = 0;
        while (g_gameModeTransitionFrames < 2) {
            Game_Tick(s_session, 1.0 / hz);
            ticks++;
        }
        Test_Check(ticks == 2 * every, "a mode switch waits a fifteenth of a second");
    }
    g_gameModeTransitionFrames = 0;
    s_session->mode = 3;
    Game_Tick(s_session, 1.0 / hz);
}

/* Uneven ticks count the same, and a long tick owes one count. */
static void checkUnevenTicks(void) {
    Game_LoopRestart();
    s_session->mode = 3;
    g_gameLoopFrameCount = 0;
    for (int pair = 0; pair < 300; pair++) {
        Game_Tick(s_session, 1.0 / 120.0);
        Game_Tick(s_session, 1.0 / 40.0);
    }
    Test_Check(g_gameLoopFrameCount == 300, "uneven ticks count the same");
    Game_Tick(s_session, 1.0);
    Test_Check(g_gameLoopFrameCount == 301, "a long tick counts once");
    Game_LoopRestart();
}

static void checkHelpers(void) {
    Test_Check(Game_StepScale(0.5f) == 1.0f && Game_StepScale(0.25f) == 0.5f, "an amount scales with the step");
    for (int i = 0; i <= 1000; i++) {
        const float share = (float)i / 1000.0f;
        const float same = Game_StepBlend(share, 0.5f);
        Test_Check(same == share, "the authored step keeps the share bit for bit");
        const float half = Game_StepBlend(share, 0.25f);
        Test_Check(fabsf(1.0f - (1.0f - half) * (1.0f - half) - share) < 1e-6f, "two blends at 0.25 make one at 0.5");
        const float quarter = 1.0f - Game_StepBlend(share, 0.125f);
        Test_Check(fabsf(1.0f - quarter * quarter * quarter * quarter - share) < 1e-5f, "four at 0.125 too");
    }
}

static void checkSelectionMessage(void) {
    s_session->phase = 0;
    g_selectionMessageStage = 5;
    g_frameElapsedTime = GAME_AUTHORED_STEP / 2.0f;
    BuildAndSubmitSessionFrame(s_session);
    Test_Check(g_selectionMessageStage == 5, "half a thirtieth of a second holds the message");
    BuildAndSubmitSessionFrame(s_session);
    Test_Check(g_selectionMessageStage == 4, "the second half counts it down");
    g_selectionMessageStage = 0;
    Test_Check(fabsf(rwFrameBuildSeconds - 2.0f) < 0.001f, "two milliseconds of build read as 2");
}

/* The game time a fade takes at a step, the built frame's own or the stepped one. */
static float fadeTime(void (*stepFade)(GameSession *), float step, u8 phase, u8 fast) {
    g_frameElapsedTime = step;
    s_session->mode = 3;
    s_session->phase = phase;
    s_session->fastFade = fast;
    s_session->timer = phase == 2 ? 1.0f : 0.0f;
    int calls = 0;
    while (s_session->phase == phase && calls < 1000) {
        stepFade(s_session);
        calls++;
    }
    Test_Check(calls < 1000, "the fade ends");
    return (float)calls * step;
}

static void checkFades(void) {
    void (*const fades[])(GameSession *) = {BuildAndSubmitSessionFrame, UpdateFadeTransition};
    for (size_t i = 0; i < sizeof fades / sizeof fades[0]; i++) {
        for (u8 phase = 1; phase <= 2; phase++) {
            for (u8 fast = 0; fast <= 1; fast++) {
                const float authored = fadeTime(fades[i], 0.5f, phase, fast);
                for (int part = 2; part <= 8; part *= 2) {
                    const float step = GAME_AUTHORED_STEP / (float)part;
                    const float lasted = fadeTime(fades[i], step, phase, fast);
                    Test_Check(fabsf(authored - lasted) <= GAME_AUTHORED_STEP, "a fade lasts as long at any step");
                }
            }
        }
    }
}

int main(void) {
    g_gameSession.ring.current = &g_gameSession.ring.frames[0];
    Game_ClockBind(fakeClock, NULL);
    static const int rates[] = {30, 60, 120, 240};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        checkCadence(rates[i]);
        checkModeSwitch(rates[i]);
    }
    checkUnevenTicks();
    checkTextureClock();
    checkHelpers();
    checkSelectionMessage();
    checkFades();
    puts("loop_count: ok");
    return 0;
}
