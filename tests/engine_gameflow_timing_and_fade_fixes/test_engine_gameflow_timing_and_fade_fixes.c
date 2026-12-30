/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the gameflow units: fades and frame timing on values that are not numbers, the
 * credits walk, backdrops on odd viewports, the boot press latch and the round start. The real
 * units run over fakes of the calls they make. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/BOOT_MODES.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/PAUSE_STATE.H"
#include "TYPES.H"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/honors_screens.h"
#include "ui/ui_scene.h"

extern void DrawSessionFade(GameSession *session);
extern void UpdateFadeTransition(GameSession *session);
extern void BeginSessionFadeIn(void *session);
extern int CompareByteStrings(u8 *a, u8 *b);
extern void BuildAndSubmitSessionFrame(GameSession *session);
extern void UpdateFrameTiming(GameSession *session);
extern void CCredits_UpdateScroll(void *session);
extern void Session_DrawFullscreenBackdrop(GameSession *session);
extern void Session_DrawIntroBackdrop(GameSession *session);
extern void Session_DrawMode4Backdrop(GameSession *session);
extern void SetFrameDirection(void *frame, void *direction);
extern void ClearFrameDirection(void *frame);
extern void Session_StartRound(GameSession *session);
extern void Session_InitializeFrontendScreenState(GameSession *session);
extern void Session_UpdateBootPakProbe(GameSession *session);
extern void SelectSpawnAndStartSession(GameSession *session, s32 target);
extern void Session_EnterPendingSessionMode(GameSession *session);
extern void StartSessionThreads(void);

/* The state the units read, with the values the game ships. */
GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct SessionCallbacks g_sessionCallbacks[21];
Shared_World g_world;
Frame *g_currentTaskFrame;
void *g_cinemaSequenceState;
s32 g_hudReferenceViewportWidth = 320, g_hudReferenceViewportHeight = 240;
s32 g_lightingBufferIndex, g_selectionMessageStage, g_gameModeTransitionFrames,
    g_gameLoopFrameCount;
s32 g_initialMatchStartPending, g_selectedLevelId, g_geometryFogEffectEnabled,
    g_roundExtraStateUsRev1;
u32 g_gameFrameCounter;
f32 g_frameElapsedTime, rwFrameBuildSeconds, g_vectorNormalizeUnitScale = 1.0f;
f32 g_frameBuildTickScale = 9.99999997e-07f;
f32 g_sessionFadeAlphaScale = 255.0f, g_sessionFrameFadeAlphaScale = 255.0f,
    g_sessionFrameFadeLimit = 1.0f;
f32 g_sessionFrameFadeRate = 0.1f, g_sessionFrameFastFadeRate = 0.5f,
    g_sessionFrameMinimumFadeStep = 0.5f;
f32 g_sessionFrameFadeHoldStep = 1.0f, g_sessionFrameFadeTransitionThreshold = -4.0f,
    g_sessionFrameFadeMaximum = 1.0f;
f32 g_skyRotorSpinScale, g_roundTimerStep, g_particleSimulationTimeScale;
f32 g_roundTransitionTimerUsRev1 = 1.0f;
char g_buildVersionTextBuffer[32], g_buildVersionFormat[] = "%s%s", g_buildDateTimeTextRev1[] = "a";
char g_buildVersionSuffix[] = "b";

s32 g_creditsSkipRequested, g_creditsReturnToFrontend, g_creditsSelectSpawnOnExit,
    g_creditsCurrentLine;
f32 g_creditsLineTimer, g_creditsScrollPosition, g_creditsNextLineDelay = 67.5f;
f32 g_creditsNormalScrollStep = 1.0f, g_creditsFastScrollStep = 0.5f,
    g_creditsViewportHeightScale = 0.045045048f;
static void *s_lines[] = {"first", "second", "third", NULL};
void *g_creditsLocalizedLines[] = {(void *)s_lines};

/* What the fakes saw. */
static int s_sprites, s_veil, s_target, s_target_calls, s_initialized, s_round_players;
static f32 s_fill_corner[2], s_sprite_scale[2];
static int s_fill_alpha, s_image_width, s_image_height;
static int s_slot_ready, s_showcase_frames;

void Hud_Fill(float, float, float x1, float y1, uint8_t, uint8_t, uint8_t, uint8_t a) {
    s_fill_corner[0] = x1;
    s_fill_corner[1] = y1;
    s_fill_alpha = a;
}
float Hud_TextAspectScale(void) {
    return 1.0f;
}
void Hud_FitBegin(uint32_t width, uint32_t height) {}
void Hud_FitEnd(void) {}
void OnScreen_GetImageDimensions(s32 resource, s32 index, s32 *width, s32 *height) {
    *width = s_image_width;
    *height = s_image_height;
}
s32 OnScreen_DrawSpriteResource(s32, s32, f32, f32, f32 scaleX, f32 scaleY, s32, u32) {
    s_sprites++;
    s_sprite_scale[0] = scaleX;
    s_sprite_scale[1] = scaleY;
    return 0;
}
void ClearDepthRect(void *, s32, s32, s32, s32, s32) {}
void UI_FadeBuilt(u8 alpha) {
    s_veil = alpha;
}
void UI_BootNoticeSet(bool) {}
/* The stage of the menu page, and what a built frame drew of its 3D. */
static UI_SceneStage s_stage = UI_STAGE_COMPLETE;
static bool s_settled = true;
static bool s_at_once;
static int s_bays, s_fighters, s_models, s_badges, s_queued;
static int s_page = -1; /* the page the menu layer draws */

int UI_SceneOwner(int) {
    return s_page;
}

UI_SceneStage UI_SceneNextStage(int) {
    return s_stage;
}
bool UI_SceneSettled(int) {
    return s_settled;
}
bool Cache_LoadAtOnce(bool at_once) {
    const bool before = s_at_once;
    s_at_once = at_once;
    return before;
}
int G_PauseStartBlack(void) {
    return 0;
}
u64 Game_ClockTicks(void) {
    return 0;
}
/* The step the tick gives the frame build. */
static float s_step = GAME_AUTHORED_STEP;
float Game_FrameStep(void);
float Game_FrameStep(void) {
    return s_step;
}
/* The saved BLOOD choice the round start reads. */
static int s_blood_choice, s_blood_level = BLOOD_LEVEL_ORIGINAL;
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    const bool amount = strcmp(name, "g_blood") == 0;
    if (!amount && strcmp(name, "g_bloodColor") != 0)
        return MOTECH_ERR_NOT_FOUND;
    *value = amount ? s_blood_level : s_blood_choice;
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: fatal: %s\n", format);
    exit(EXIT_FAILURE);
}
s32 Cache_FinishResourceSlot(void) {
    return s_slot_ready;
}
int S_GameplayHold(bool held);
int S_GameplayHold(bool held) {
    (void)held;
    return 0;
}
int S_MusicGain(float gain, uint32_t milliseconds);
int S_MusicGain(float gain, uint32_t milliseconds) {
    (void)gain;
    (void)milliseconds;
    return 0;
}
void G_MusicCut(void);
void G_MusicCut(void) {}
void G_MusicPlay(uint32_t track);
void G_MusicPlay(uint32_t track) {
    (void)track;
}
uint32_t G_MusicCurrent(void);
uint32_t G_MusicCurrent(void) {
    return 0;
}
int IN_Rumble(int player, float strength, uint32_t milliseconds);
int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    (void)player;
    (void)strength;
    (void)milliseconds;
    return 0;
}
bool G_LevelTourFlies(float *seconds) {
    (void)seconds;
    return false;
}
void G_ShowcaseFrame(void) {
    s_showcase_frames++;
}
void Cache_SelectResourceSlot(s32 heap, s32 slot) {}
void Cache_RunCompactionPasses(s32 heap) {}
void Game_FrameBuilt(void *ring, void *frame) {
    g_gameFrameCounter++;
}
void Game_FrameSkipped(void) {}
void Hud_FrameOpen(void) {}
void CCinema_UpdateSequence(void) {}
void Camera_UpdateViewportLayoutAndBounds(void *players) {}
void Control_TrackControllerPakChanges(void) {}
void Defs_ToggleSavedFlag(void) {}
void Geometry_InitializeModelRenderState(void) {}
void Menu_DrawCharacterPreviews(bool fighters) {
    s_bays++;
    s_fighters += fighters;
    s_queued += !s_at_once;
}
void Menu_DrawHonorsModel(void) {
    s_badges++;
    s_queued += !s_at_once;
}
void Menu_DrawModels(void) {
    s_models++;
    s_queued += !s_at_once;
}
void Onscrn_WarmFontCache(f32 width, f32 height) {}
void R_InterpGlobalBeginTick(void) {}
void TextLoad_ResetTextureCache(void) {}
int G_FrontendActive(void) {
    return 1;
}
s32 Menu_CountLiveNodes(void *head) {
    return 0;
}
void AdvanceGameClock(GameSession *session) {}
void Capture_FrameBuilt(int, float, int, int) {}
int Capture_StillDue(void) { return 0; }
size_t R_LevelLightWallsLeft(size_t *all);
size_t R_LevelLightWallsLeft(size_t *all) { return all ? *all = 0 : 0; }
void R_ModelWeaponLight(void *out);
void R_ModelWeaponLight(void *out) { (void)out; }
s32 Cinema_GetPlaybackPauseState(void) {
    return 0;
}
s32 Cinema_GetSequenceRequest(void) {
    return 0;
}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
s32 Cinema_IsSequenceInWindow(void) {
    return 0;
}
void Cinema_EndSequence(void) {}
void Track_RequestCameraRefresh(void) {}
void *Playerai_GetFirstPlayer(void *pool) {
    return NULL;
}
void SelectSpawnAfterCredits(void *session, s32 spawn) {}
void SetTransitionTarget(struct GameSession *session, int target) {
    s_target = target;
    s_target_calls++;
}
void Control_CommitControllerInputs(void) {}
s32 g_introSelectedItem, g_introSelectionState, g_frontendScreenInitialized, g_pakStartButtonLatched;
s32 g_pakRequestLatched, g_pakScanActive;
f32 g_introInitialFadeTimer;
void Frontend_RequestScreenMode(s32 value) {}
static int s_probed; /* the ports the boot probed, one decimal digit each, port 0 as 1 */
void Note_ProbeStatus(s32 port) {
    s_probed = s_probed * 10 + (int)port + 1;
}
void Control_SetControllerMode(s32 mode) {}
void G_SoundStopExcept(u32 key) {}
void Player_InitializePlayerPool(void *pool, s32 count, s32 active) {}
void Pools_ResetActorPools(void *pool, s32 count) {
    s_round_players = count;
}
s32 Scene_FindPlacedObjectsByKey(void *world, s32 kind, s32 key, Shared_Placed *out, s32 max) {
    return key == 7;
}
void CCollision_Initialize(void) {}
s32 Control_IsSnapshotActive(void) {
    return 0;
}
s32 Control_GetSnapshotActorId(void) {
    return 0;
}
void Control_RestoreActorSnapshot(void) {}
void Scene_InitPreview(void *world, int resource) {}
void Scene_SetSelection(void *world, s32 selection, s32 mode) {}
void TextLoad_ResetArtsendTextureState(void) {}

static GameSession *const s_session = &g_gameSession;
static Frame s_frame;

static void fadeTo(u8 phase, u8 fast, f32 timer) {
    s_session->mode = 3;
    s_session->phase = phase;
    s_session->fastFade = fast;
    s_session->timer = timer;
}

static int buildFramesUntil(u8 phase, int limit) {
    int frames = 0;
    while (s_session->phase != phase && frames < limit) {
        g_frameElapsedTime = GAME_AUTHORED_STEP;
        BuildAndSubmitSessionFrame(s_session);
        frames++;
    }
    return frames;
}

/* The veil of the sequence screens: opaque outside the fade range and for a timer that is not a
 * number. */
static void checkSessionFade(void) {
    static const struct {
        f32 timer;
        int alpha;
    } cases[] = {{0.0f, 255},  {-0.0f, 255},  {0.5f, 128},      {1.0f, 0}, {2.0f, 0},
                 {-3.0f, 255}, {INFINITY, 0}, {-INFINITY, 255}, {NAN, 255}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        s_session->timer = cases[i].timer;
        s_fill_alpha = -1;
        DrawSessionFade(s_session);
        Test_Check(s_fill_alpha == cases[i].alpha, "session fade alpha");
    }
}

/* The live fade of the built frame, in and out at both rates, and the older step beside it. */
static void checkFadeSteps(void) {
    for (u8 fast = 0; fast <= 1; fast++) {
        fadeTo(1, fast, 0.0f);
        Test_Check(buildFramesUntil(0, 100) <= (fast ? 5 : 21), "fade in ends");
        Test_Check(s_session->timer == 1.0f && s_session->fastFade == 0, "fade in lands on one");
        fadeTo(2, fast, 1.0f);
        Test_Check(buildFramesUntil(1, 100) <= (fast ? 10 : 27), "fade out ends");
        Test_Check(s_session->mode == 20 && s_session->previousMode == 3 &&
                       s_session->timer == 0.0f,
                   "fade out enters the transition mode");
    }
    BeginSessionFadeIn(s_session);
    g_frameElapsedTime = GAME_AUTHORED_STEP;
    for (int i = 0; i < 100 && s_session->phase != 0; i++) {
        UpdateFadeTransition(s_session);
    }
    Test_Check(s_session->phase == 0 && s_session->timer == 1.0f, "stepped fade in ends");
    Test_Check(CompareByteStrings(NULL, (u8 *)"a") == -1 &&
                   CompareByteStrings((u8 *)"a", NULL) == -1,
               "a missing string does not compare");
}

/* The step is the one of the tick whatever stood in it before, so no refresh rate or host clock
 * reaches the session. */
static void checkFrameTiming(void) {
    static const f32 before[] = {0.0f, -1.0f, 15.0f / 984.0f, 15.0f / 37.0f, 15.0f, INFINITY, NAN};
    static const f32 lengths[] = {0.5f, 0.25f, 0.125f, 0.0625f}; /* 30, 60, 120 and 240 ticks a second */
    const size_t steps = sizeof before / sizeof before[0];
    for (size_t l = 0; l < sizeof lengths / sizeof lengths[0]; l++) {
        s_step = lengths[l];
        fadeTo(0, 0, 1.0f);
        s_session->transitionTime = 0.0f;
        for (size_t i = 0; i < steps; i++) {
            g_frameElapsedTime = before[i];
            UpdateFrameTiming(s_session);
            Test_Check(g_frameElapsedTime == s_step, "the frame time is the step of the tick");
        }
        Test_Check(s_session->transitionTime == (f32)steps * s_step, "the mode time counts the steps");
    }
    s_step = GAME_AUTHORED_STEP;
    Test_Check(s_veil == 0, "a finished fade builds no veil");
    Test_Check(s_showcase_frames == 0, "a skipped frame steps no showcase");
    s_slot_ready = 1;
    Game_AuthoredFrameNote(false);
    UpdateFrameTiming(s_session);
    Test_Check(s_showcase_frames == 0, "a frame between two authored ones steps no showcase");
    Game_AuthoredFrameNote(true);
    UpdateFrameTiming(s_session);
    s_slot_ready = 0;
    Test_Check(s_showcase_frames == 1, "an authored frame steps the showcase once");
}

/* The walk stops on the terminator and leaves the credits when the last delay runs out. */
static void checkCredits(void) {
    static const s32 heights[] = {1, 240, 777, 1999};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
        g_hudReferenceViewportHeight = heights[i];
        g_creditsCurrentLine = 0;
        g_creditsSkipRequested = 0;
        g_creditsReturnToFrontend = 1;
        g_creditsScrollPosition = (f32)heights[i];
        g_frameElapsedTime = GAME_AUTHORED_STEP;
        s_target_calls = 0;
        for (int frame = 0; frame < 10000 && s_target_calls == 0; frame++) {
            CCredits_UpdateScroll(s_session);
        }
        Test_Check(g_creditsCurrentLine == 3, "the credits stop on the terminator");
        Test_Check(s_target_calls == 1 && s_target == 1, "the credits leave for the frontend");
        Test_Check(isfinite(g_creditsScrollPosition), "the scroll stays finite");
    }
    g_hudReferenceViewportHeight = 240;
}

/* Every backdrop covers the reference viewport at any size, and a picture with no size draws no
 * sprite. */
static void checkBackdrops(void) {
    static const s32 sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        const f32 width = (f32)sizes[i][0], height = (f32)sizes[i][1];
        g_hudReferenceViewportWidth = sizes[i][0];
        g_hudReferenceViewportHeight = sizes[i][1];
        fadeTo(0, 0, 0.0f);
        DrawSessionFade(s_session);
        Test_Check(s_fill_corner[0] == width && s_fill_corner[1] == height,
                   "the veil covers the viewport");

        s_image_width = s_image_height = 0;
        s_sprites = 0;
        Session_DrawFullscreenBackdrop(s_session);
        Session_DrawIntroBackdrop(s_session);
        Session_DrawMode4Backdrop(s_session);
        Test_Check(s_sprites == 0, "a picture with no size draws nothing");

        s_image_width = 320;
        s_image_height = 240;
        Session_DrawFullscreenBackdrop(s_session);
        Test_Check(s_sprite_scale[0] == width / 320.0f && s_sprite_scale[1] == height / 240.0f,
                   "fullscreen scale");
        Session_DrawIntroBackdrop(s_session);
        Test_Check(s_sprite_scale[0] == width / 320.0f && s_sprite_scale[1] == height / 240.0f,
                   "first logo scale");
        Session_DrawMode4Backdrop(s_session);
        Test_Check(s_sprites == 3 && s_sprite_scale[1] == height / 240.0f, "second logo scale");
    }
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
}

static void checkBootPress(void) {
    G_BootStart();
    G_BootPress();
    Test_Check(!G_BootTake(BOOT_MODE_PAK_PROBE), "a press before the step does not count");
    G_BootPress();
    Test_Check(G_BootTake(BOOT_MODE_PAK_PROBE) && !G_BootTake(BOOT_MODE_PAK_PROBE),
               "a press counts once");
    G_BootPress();
    Test_Check(!G_BootTake(-1), "no step takes no press");
    StartSessionThreads();
    Test_Check(g_gameSession.enabled == 0, "the session waits for the frame ring");
    G_SequenceEnd();
    G_BootPress();
    Test_Check(!G_SequenceEnterTake(), "a press outside a sequence is dropped");
    G_BootPress();
    Test_Check(G_SequencePending() && G_SequenceTake() && !G_SequenceTake(),
               "a sequence press counts once");
}

/* The pak probe of the boot probes every port as it starts and leaves for the port notice on its first tick. */
static void checkBootPakProbe(void) {
    s_probed = s_target_calls = 0;
    Session_InitializeFrontendScreenState(s_session);
    Test_Check(s_probed == 12345678, "each port is probed once");
    Session_UpdateBootPakProbe(s_session);
    Test_Check(s_target_calls == 1 && s_target == BOOT_MODE_PORT_NOTICE, "the first tick leaves for the port notice");
}

static void countInitialize(GameSession *session) {
    s_initialized++;
}

static int s_calls_reset, s_resumed;

void Com_RngResume(void);
void Com_RngResume(void) {
    s_resumed++;
}

void Fighter_SoundReset(void) {
}
void FragTag_CallsReset(void) {
    s_calls_reset++;
}

static void checkRoundAndModes(void) {
    s_session->selector = 7;
    g_gameLoopFrameCount = 900;
    g_world.elapsed = 12.5f;
    Session_StartRound(s_session);
    Test_Check(g_gameLoopFrameCount == 0 && s_calls_reset == 1,
               "a round counts its frames from 0 and forgets the frag tag calls");
    Test_Check(s_resumed == 1, "it draws from where the start of the match left the random streams");
    Test_Check(g_world.elapsed == 0.0f, "the pickups of a round turn from its start, however long the menu took");
    Test_Check(s_round_players == COM_SEAT_MAX &&g_skyRotorSpinScale == 1.0f && g_roundTimerStep == 1.0f,
               "round start");
    SelectSpawnAndStartSession(s_session, 7);
    Test_Check(s_session->selector == 7 && s_session->target == 13 && s_session->phase == 2,
               "a placed spawn");
    SelectSpawnAndStartSession(s_session, -1);
    Test_Check(s_session->selector == 0, "a missing spawn falls to the first");

    g_sessionCallbacks[13].initialize = countInitialize;
    g_gameModeTransitionFrames = 2;
    s_session->transitionBlocked = 0;
    s_session->transitionTime = 9.0f;
    Session_EnterPendingSessionMode(s_session);
    Test_Check(s_session->mode == 13 && s_session->transitionTime == 0.0f && s_initialized == 1,
               "the pending mode");
}

/* A round takes the saved BLOOD COLOR and BLOOD with no options row turned. */
static void checkRoundBlood(void) {
    static const BloodMode modes[] = {BLOOD_RED, BLOOD_GREEN, BLOOD_NONE};
    for (s_blood_choice = 0; s_blood_choice < (int)(sizeof modes / sizeof modes[0]); s_blood_choice++) {
        g_gameSettings.bloodMode = (u8)(modes[s_blood_choice] == BLOOD_NONE ? BLOOD_RED : BLOOD_NONE);
        Session_StartRound(s_session);
        Test_Check(g_gameSettings.bloodMode == modes[s_blood_choice], "a round starts with the saved blood color");
    }
    s_blood_choice = 0;
    s_blood_level = BLOOD_LEVEL_OFF;
    Session_StartRound(s_session);
    Test_Check(g_gameSettings.bloodMode == BLOOD_NONE, "BLOOD at OFF starts a round with none");
    s_blood_level = BLOOD_LEVEL_HIGH;
    Session_StartRound(s_session);
    Test_Check(g_gameSettings.bloodMode == BLOOD_RED, "HIGH starts one in the saved color");
    s_blood_level = BLOOD_LEVEL_ORIGINAL;
}

static void checkDirection(void) {
    CVector3 direction = {0.0f, 0.0f, 0.0f};
    SetFrameDirection(&s_frame, &direction);
    Test_Check(s_frame.direction.x == 0.0f && s_frame.direction.y == 0.0f &&
                   s_frame.direction.z == 0.0f,
               "a zero direction stays zero");
    direction.y = -419.0f;
    SetFrameDirection(&s_frame, &direction);
    Test_Check(s_frame.direction.y == -1.0f, "a direction is a unit vector");
    ClearFrameDirection(&s_frame);
    Test_Check(s_frame.direction.x == 0.0f && s_frame.direction.y == 0.0f, "a cleared direction");
}

/* The 3D of a menu page: nothing while its doors move, black bays while its pictures fade in, the fighters on the last step of
 * the doors and the models on the glass once they have shut, with every model read at once. PLAYER AWARDS and CAREER STATS have
 * theirs in every frame that draws the page, on the way in and on the way out. */
static void checkMenuModels(void) {
    static const struct {
        UI_SceneStage stage;
        bool settled;
        int bays, fighters, models, badges, page;
    } cases[] = {{UI_STAGE_MOVING, false, 0, 0, 0, 0, -1},
                 {UI_STAGE_SHUT, true, 1, 0, 0, 1, -1},
                 {UI_STAGE_COMPLETE, false, 1, 1, 0, 1, -1},
                 {UI_STAGE_COMPLETE, true, 1, 1, 1, 1, -1},
                 {UI_STAGE_MOVING, false, 0, 0, 0, 0, HONORS_OWNER_HUB},
                 {UI_STAGE_MOVING, false, 1, 1, 0, 1, HONORS_OWNER_AWARDS},
                 {UI_STAGE_MOVING, false, 1, 1, 0, 1, HONORS_OWNER_CAREER},
                 {UI_STAGE_COMPLETE, false, 1, 1, 0, 1, HONORS_OWNER_AWARDS},
                 {UI_STAGE_COMPLETE, true, 1, 1, 1, 1, HONORS_OWNER_CAREER}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        s_stage = cases[i].stage;
        s_settled = cases[i].settled;
        s_page = cases[i].page;
        s_bays = s_fighters = s_models = s_badges = s_queued = 0;
        BuildAndSubmitSessionFrame(s_session);
        Test_Check(s_bays == cases[i].bays && s_fighters == cases[i].fighters && s_models == cases[i].models &&
                       s_badges == cases[i].badges,
                   "a built frame draws the 3D its page is ready for");
        Test_Check(s_queued == 0 && !s_at_once, "a bay never waits for a queued model, and the rest of the game may queue again");
    }
    s_page = -1;
}

int main(void) {
    g_gameSession.ring.current = &s_frame;
    G_PauseStateReset();
    checkMenuModels();
    checkSessionFade();
    checkFadeSteps();
    checkFrameTiming();
    checkCredits();
    checkBackdrops();
    checkBootPress();
    checkBootPakProbe();
    checkRoundAndModes();
    checkRoundBlood();
    checkDirection();
    puts("ok");
    return 0;
}
