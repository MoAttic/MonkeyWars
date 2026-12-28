/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A click or a confirm ends the camera that opens a match, on a cartridge level and on a pack
 * arena. The press latch, the mode update and the arena tour are real. The camera track, the level
 * and the engine are faked. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/LEVEL_TOUR.H"
#include "assets/pack_additive.h"
#include "game/g_public.h"
#include "level/level_tour.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

extern void UpdateGameMode(void *session);

enum {
    TOUR_MODE = 12,
    MATCH_MODE = 13,
    FADE_OUT = 2,
    ARENA_KEY = 3010 + 10 * 40,
    TOUR_SECONDS = 8
};

Shared_World g_world;
GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct ControllerProfile g_combinedControllerProfile;
struct SessionCallbacks g_sessionCallbacks[21];
char g_botControllerProfile[4096];
f32 g_snapshotModeTransitionTimer = 1.0f;
float g_timedTransitionDurationScale = 1.0f;
float g_gameClockTicksPerSecond = 15.0f;
float g_frameElapsedTime = 0.5f;
s32 g_sessionUpdateResetFlag;
int g_sessionUpdateCount;
int g_gameModeTransitionFrames;

static GameplayCamera s_view;
static bool s_track; /* the camera track of a cartridge level flies */
static int s_fades, s_placed, s_refreshed;
static float s_seconds;

/* ---- the camera track ---- */

int Cinema_IsSequenceActive(void) {
    return s_track;
}
s32 Cinema_IsSequenceIdle(void) {
    return !s_track;
}
s32 CCinema_ProcessPendingTrack(void) {
    return 0;
}
void Cinema_RequestSequenceFade(void) {
    ++s_fades;
}

/* ---- the pack arena ---- */

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    static const Pack_Arena arena = {
        .level = 40, .name = "fixture:hall", .directory = "levels/fixture/hall"};
    return level == arena.level ? &arena : nullptr;
}
MoTechVfs *Scene_LevelsVfs(void) {
    return nullptr;
}
int LevelTour_Load(MoTechVfs *vfs, const char *directory, LevelTour **out, char *why,
                   size_t capacity) {
    static int tour;
    (void)vfs, (void)directory, (void)why, (void)capacity;
    *out = (LevelTour *)&tour;
    return MOTECH_OK;
}
bool LevelTour_At(const LevelTour *tour, float seconds, float eye[3], float target[3]) {
    (void)tour;
    s_seconds = seconds;
    eye[0] = eye[1] = eye[2] = 0.0f;
    target[0] = target[1] = 0.0f;
    target[2] = 1.0f;
    return true;
}
float LevelTour_Seconds(const LevelTour *tour) {
    (void)tour;
    return (float)TOUR_SECONDS;
}
void LevelTour_Free(LevelTour *tour) {
    (void)tour;
}

/* ---- the engine ---- */

_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "match_opening: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry, (void)name;
    *value = 0;
    return MOTECH_OK;
}
int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}
int UI_ScreenClose(int owner) {
    (void)owner;
    return MOTECH_OK;
}
int UI_ScreenOpen(int owner) {
    (void)owner;
    return MOTECH_OK;
}
void R_InterpGlobalReset(void) {}
s32 Control_IsSnapshotActive(void) {
    return 0;
}
void Control_TickSnapshotCountdown(void) {}
void Session_ResetMode4Effects(GameSession *session) {
    (void)session;
}
void AdvanceBootOnPress(GameSession *session) {
    (void)session;
}
void UpdateFrameTiming(void *session) {
    (void)session;
}
void Pools_ResetActorPools(void *owner, s32 count) {
    (void)owner, (void)count;
}
void Player_InitializePlayerPool(void *pool, s32 count, s32 active) {
    (void)pool, (void)count, (void)active;
}
void ContPad_InitControllerInput(void *input, void *attributes) {
    (void)input, (void)attributes;
}
void Scene_SetSelection(void *state, s32 selection, s32 mode) {
    (void)state, (void)selection, (void)mode;
}
void Scene_LoadPreviewBufferA(void *world) {
    (void)world;
}
void Scene_LoadPreviewBufferB(void *world) {
    (void)world;
}
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) {
    s_refreshed += camera == &s_view;
}
f32 Graphu64_GetHorizontalAngle(CVector3 *direction) {
    return direction->x;
}
f32 Graphu64_GetVerticalAngle(CVector3 *direction) {
    return direction->y;
}
void Gsky_SetPlayerViewInputs(GameplayCamera *camera, s32 bob, f32 yaw, f32 pitch, f32 sway,
                              f32 roll, f32 x, f32 y, f32 z, f32 height, Shared_Quad rotation,
                              void *floor, f32 blend, f32 fov) {
    (void)camera, (void)bob, (void)yaw, (void)pitch, (void)sway, (void)roll, (void)x, (void)y,
        (void)z;
    (void)height, (void)rotation, (void)floor, (void)blend, (void)fov;
    ++s_placed;
}

/* Every case starts with no sequence open and a session that stands clear in one mode. */
static void start(int mode) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_combinedControllerProfile, 0, sizeof g_combinedControllerProfile);
    G_BootStart();
    G_SequenceEnd();
    g_gameSession.players->active.head = (void *)&s_view;
    g_gameSession.mode = mode;
    g_gameSession.timer = 1.0f;
    s_track = false;
    s_fades = s_placed = s_refreshed = 0;
}

/* The match opens its sequence in the mode before it, and the track flies on into the match. */
static void start_track(void) {
    start(MATCH_MODE);
    (void)G_SequenceEnterTake();
    s_track = true;
}

static void start_tour(void) {
    start(TOUR_MODE);
    g_gameSession.selector = ARENA_KEY;
    Test_Check(G_LevelTourReset(&g_gameSession), "the arena has a tour");
    Test_Check(G_LevelTourInput(&g_gameSession) && g_gameSession.phase == 0,
               "the tour flies until something ends it");
}

static void a_confirm_fades_the_track(void) {
    start_track();
    UpdateGameMode(&g_gameSession);
    Test_Check(s_fades == 0, "an untouched track flies on");
    G_SequencePress(true, false);
    UpdateGameMode(&g_gameSession);
    Test_Check(s_fades == 0, "a movement key does not end the track");
    G_SequencePress(true, true);
    UpdateGameMode(&g_gameSession);
    Test_Check(s_fades > 0, "a click or a confirm fades the track");
}

static void play_takes_no_press(void) {
    start_track();
    s_track = false;
    UpdateGameMode(&g_gameSession);
    s_track = true; /* a track of the match itself, such as that of a boss */
    G_SequencePress(true, true);
    UpdateGameMode(&g_gameSession);
    Test_Check(s_fades == 0, "a shot in play ends no later track");
}

static void a_menu_press_is_no_skip(void) {
    start(MATCH_MODE);
    G_SequencePress(true, true);
    Test_Check(!G_SequenceEnterTake(),
               "the confirm that started the match does not skip its opening");
}

static void any_press_ends_the_demo(void) {
    start(MATCH_MODE);
    g_gameSettings.counters.transitionActive = 1;
    G_SequenceBegin();
    G_SequencePress(false, false);
    Test_Check(!G_SequencePending(), "no press ends no demo");
    G_SequencePress(true, false);
    Test_Check(G_SequenceTake(), "any key or button ends the demo");
}

static void a_confirm_fades_the_tour(void) {
    start_tour();
    G_SequencePress(true, true);
    Test_Check(G_LevelTourInput(&g_gameSession) && g_gameSession.phase == FADE_OUT &&
                   g_gameSession.target == MATCH_MODE && g_gameSession.mode == TOUR_MODE &&
                   g_gameSession.timer == 1.0f,
               "a click or a confirm fades the tour to black from the picture that shows");
    G_LevelTourFrame();
    Test_Check(s_placed == 1, "the camera flies on under the fade");
    g_gameSession.timer = 0.4f;
    G_SequencePress(true, true);
    Test_Check(G_LevelTourInput(&g_gameSession) && g_gameSession.phase == FADE_OUT &&
                   g_gameSession.timer == 0.4f,
               "a second click does not start the fade again");
}

/* A pad word holds the four ways of the stick beside its buttons. */
static void a_stick_leaves_the_tour(void) {
    start_tour();
    for (int bit = 0; bit < 20; ++bit) {
        g_combinedControllerProfile.pressedButtons = (s32)(1u << (unsigned)bit);
        G_SequencePress(true, false);
        Test_Check(G_LevelTourInput(&g_gameSession) && g_gameSession.phase == 0,
                   "a stick or a button that confirms nothing leaves the tour alone, as it leaves "
                   "the track");
    }
    G_SequencePress(true, true);
    Test_Check(G_LevelTourInput(&g_gameSession) && g_gameSession.phase == FADE_OUT,
               "and a confirm ends it still");
}

static void the_tour_tells_where_it_is(void) {
    float seconds = -1.0f;
    start_tour();
    g_world.frozen = 1;
    G_LevelTourFrame();
    Test_Check(!G_LevelTourFlies(&seconds) && seconds == -1.0f && s_refreshed == 0,
               "no tour flies while its level loads");
    g_world.frozen = 0;
    for (int frame = 0; frame < 30; ++frame)
        G_LevelTourFrame();
    Test_Check(s_placed == 31 && s_refreshed == 30,
               "each frame of a running world shows the camera where it is");
    Test_Check(G_LevelTourFlies(&seconds) && seconds == 1.0f && G_LevelTourFlies(nullptr),
               "a second into the tour");
    g_gameSession.mode = MATCH_MODE;
    Test_Check(!G_LevelTourFlies(nullptr), "the match is no tour");
}

static void a_tour_ends_by_itself(void) {
    start_tour();
    for (int frame = 0; frame < TOUR_SECONDS * 30; ++frame)
        G_LevelTourFrame();
    Test_Check(G_LevelTourInput(&g_gameSession) && g_gameSession.phase == FADE_OUT &&
                   g_gameSession.target == MATCH_MODE,
               "one pass fades into the match");
    G_LevelTourFrame();
    Test_Check(s_seconds == (float)TOUR_SECONDS, "the camera holds the last place under the fade");
}

int main(void) {
    a_confirm_fades_the_track();
    play_takes_no_press();
    a_menu_press_is_no_skip();
    any_press_ends_the_demo();
    a_confirm_fades_the_tour();
    a_stick_leaves_the_tour();
    the_tour_tells_where_it_is();
    a_tour_ends_by_itself();
    return 0;
}
