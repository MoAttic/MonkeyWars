/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The top level game flow, run for real and stepped by Game_Tick as the frame loop does:
 *   title        boot to title over the press latch, press and fade to the main menu, the skipped
 * intro, a long idle. demo         the attract demo, its abort by button and by press, its timeout
 * back into the boot. pause        Start of each of four players, options and both confirmations,
 * resume, skip, shuffle and quit. loop         main menu, match, pause, results and back, twice,
 * with rapid and refused input. determinism  poisoned fresh processes at odd resolutions and host
 * rates give one digest for one input. The screen stack, audio, scene and cache units are stand
 * ins. Every scenario and every input of the matrix is a CTest entry, so the statics of the game
 * units start fresh.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/cover_screens.h"
#include "PORT/ARENA_ROTATION.H"
#include "../test_menu_steps.h"
#include "../test_fresh.h"
#include "../test_text.h"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "PORT/PAUSE_STATE.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/MENU_SEAM.H"
#include "UTIL/HEAP.H"
#include "audio/s_events.h"
#include "client/cl_quick_match.h"
#include "game/g_public.h"
#include "input/in_plugin.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/title_state.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include <math.h>

/* The tick rate of the flow. Every tick builds one frame. */
enum { SIM_HZ = 60 };

extern void Player_UpdateWorldPlayers(CPlayerPool *world);
extern void Random_SetupRandomTeams(void);
extern int Frontend_BeginTitleFade(void);
extern int Frontend_BeginModeFade(int target);
extern void Frontend_InitMatchResultsMenu(void);
extern void G_ResultsFrameTick(double seconds);
extern int G_MenuResultsAction(int owner, const MwuiAction *action);
extern int G_MenuTitleAction(int owner, const MwuiAction *action);
extern int G_MenuPauseAction(int owner, const MwuiAction *action);
extern void BeginModeTransition(GameSession *session, s32 targetMode);
extern void Session_InitializeMode8Scene(GameSession *session);
extern void Session_DrawMode8Session(GameSession *session);
extern void Session_HandleMode9Input(GameSession *session);
extern void Session_DrawMode9Session(GameSession *session);
extern void Session_InitializeFrontendScreenState(GameSession *session);
extern void Session_UpdateBootPakProbe(GameSession *session);
extern void Session_UpdateMode6(GameSession *session);
extern void Session_EnterPendingSessionMode(GameSession *session);
extern void Session_DrawSessionWithRoundTimeout(GameSession *session);

enum { MODE_NOTICE = 6, MODE_TITLE = 8, MODE_MATCH = 13, MODE_SWITCH = 20 };
enum { PAGE_RESULTS = 17, PAGE_ARCADE = 20018, PLAYERS = 4, STACK = 16, LAYERS = 8, LOG = 512 };

/* The state the flow reads and writes, and the data a case sets. */
GameSession g_gameSession;
Shared_Game g_gameSettings;
Shared_World g_world;
const struct NetSeam *g_netSeam;
LevelGoal g_currentResultMode;
struct ControllerProfile g_controllerProfiles[IN_PLAYERS], g_combinedControllerProfile;
struct RumbleNodePoolView g_controllerRumblePool;
Snapshot g_controllerActorSnapshot;
s32 g_controllerSnapshotProfileValues[IN_PLAYERS], g_controllerSetupSaved;
struct Heap g_runtimeHeap;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
struct PlayerSettingsOptionRow g_characterPortraitRecords[32];
JoinNameEntry g_joinPlayerNamesDefault[128];
ScreenManager *g_screenManager;
Frame *g_currentTaskFrame;
void *g_cinemaSequenceState;
u32 g_renderFrameBufferCount = 2, g_gameFrameCounter, g_gameLoopFrameCount;
u8 g_controllerPresenceBits[4] = {1, 1, 1, 1};
s32 g_hudReferenceViewportWidth = 4, g_hudReferenceViewportHeight = 4;
s32 g_lightingBufferIndex, g_selectionMessageStage, g_sessionUpdateResetFlag = 1, g_selectedLevelId;
s32 g_expansionMemoryIntroEnabled = 1, g_initialMatchStartPending;
s32 g_mode4TextureEffectState;
s32 g_pakProbeRequested, g_pakRequestLatched, g_pakScanActive, g_pakUsable;
s32 g_systemBootMarkerComparison;
int g_frontendEntryState, g_gameModeTransitionFrames, g_sessionUpdateCount;
s32 g_introSelectedItem, g_introSelectionState, g_frontendScreenInitialized, g_pakStartButtonLatched;
f32 g_introInitialFadeTimer;
double g_tickSeconds;
extern float g_sessionFrameMinimumFadeStep;
float g_frameElapsedTime = 1.0f, g_skyEffectProjectionMatrix[16];
f32 rwFrameBuildSeconds;

static void match_begin(GameSession *session);

struct SessionCallbacks g_sessionCallbacks[21] = {
    [0] = {(SessionCallback *)Session_InitializeFrontendScreenState, (SessionCallback *)Session_UpdateBootPakProbe,
           nullptr},
    [MODE_NOTICE] = {nullptr, (SessionCallback *)Session_UpdateMode6, nullptr},
    [MODE_TITLE] = {(SessionCallback *)Session_InitializeMode8Scene, nullptr,
                    (SessionCallback *)Session_DrawMode8Session},
    [9] = {nullptr, (SessionCallback *)Session_HandleMode9Input,
           (SessionCallback *)Session_DrawMode9Session},
    [MODE_MATCH] = {(SessionCallback *)match_begin, nullptr,
                    (SessionCallback *)Session_DrawSessionWithRoundTimeout},
    [MODE_SWITCH] = {nullptr, (SessionCallback *)Session_EnterPendingSessionMode, nullptr},
};

/* What the stand ins saw and what a case asks of them. */
static int s_stack[LAYERS][STACK], s_depth[LAYERS];
static char s_log[LOG];
static uint64_t s_flow_hash, s_draw_hash, s_random;
static int s_skip_intro, s_quick, s_cup, s_stage_left, s_quit_requests;
static unsigned s_start_mask;
static SharedPlayer s_players[PLAYERS];
static int s_probed; /* the ports the boot probed, one decimal digit each, port 0 as 1 */
static struct GameplayCamera s_cameras[PLAYERS];
static ScreenManager s_screens;
static unsigned char s_profiles[4096];
static double s_host_seconds;

static uint64_t mix(uint64_t hash, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ at[i]) * UINT64_C(1099511628211);
    }
    return hash;
}

static void mix_value(uint64_t *hash, int64_t value) {
    *hash = mix(*hash, &value, sizeof value);
}

/* Appends one call to the log and to the flow digest. */
static void note(const char *format, ...) {
    char entry[32];
    va_list args;
    va_start(args, format);
    Test_TextList(entry, sizeof entry, format, args);
    va_end(args);
    s_flow_hash = mix(s_flow_hash, entry, strlen(entry));
    const size_t used = strlen(s_log);
    Test_Text(s_log + used, sizeof s_log - used, "%s", entry);
}

static int layer_of(int owner) {
    return owner == TITLE_OWNER_BACKDROP ? UI_LAYER_HUD
           : owner == COVER_OWNER_RESULTS ? UI_LAYER_COVER
                                         : UI_LAYER_MENU;
}

static int find_open(int owner) {
    const int layer = layer_of(owner);
    for (int i = 0; i < s_depth[layer]; i++) {
        if (s_stack[layer][i] == owner) {
            return i;
        }
    }
    return -1;
}

static void drop_at(int layer, int at) {
    memmove(&s_stack[layer][at], &s_stack[layer][at + 1],
            (size_t)(s_depth[layer] - at - 1) * sizeof s_stack[0][0]);
    s_depth[layer]--;
}

int UI_ScreenTop(int layer) {
    return s_depth[layer] > 0 ? s_stack[layer][s_depth[layer] - 1] : -1;
}

int UI_ScreenOpen(int owner) {
    const int layer = layer_of(owner), at = find_open(owner);
    if (at >= 0) {
        drop_at(layer, at);
    }
    Test_Check(s_depth[layer] < STACK, "the screen stack has room");
    s_stack[layer][s_depth[layer]++] = owner;
    note("o%d ", owner);
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    const int at = find_open(owner);
    if (at < 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    drop_at(layer_of(owner), at);
    note("c%d ", owner);
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    s_depth[layer_of(owner)] = 0;
    s_stack[layer_of(owner)][s_depth[layer_of(owner)]++] = owner;
    note("cut%d.%d ", owner, (int)how);
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

void UI_SceneRaise(int layer, int events) {
    (void)layer;
    (void)events;
}

bool G_FrontendActive(void) {
    return UI_ScreenTop(UI_LAYER_MENU) >= 0;
}

/* The port notice and the veil over it, as the built frames report them. */
static struct {
    bool shown;
    int frames;                 /* the built frames that showed it */
    uint8_t first, least, last; /* the veil on the first and the last of them, and the clearest one */
} s_notice;

void UI_BootNoticeSet(bool active) {
    s_notice.shown = active;
}

void MatchOverlay_Clear(void) {}
void UI_FadeBuilt(uint8_t alpha) {
    mix_value(&s_flow_hash, alpha);
    Test_Check(s_notice.shown == (g_gameSession.mode == MODE_NOTICE), "the port notice shows in its own mode alone");
    if (!s_notice.shown) {
        return;
    }
    if (s_notice.frames++ == 0) {
        s_notice.first = s_notice.least = alpha;
    }
    s_notice.least = alpha < s_notice.least ? alpha : s_notice.least;
    s_notice.last = alpha;
}

/* The 3D of a menu page draws at once. */
UI_SceneStage UI_SceneNextStage(int layer) {
    (void)layer;
    return UI_STAGE_COMPLETE;
}

bool UI_SceneSettled(int layer) {
    (void)layer;
    return true;
}

int UI_SceneOwner(int layer) {
    return UI_ScreenTop(layer);
}

bool Cache_LoadAtOnce(bool at_once);
bool Cache_LoadAtOnce(bool at_once) {
    return !at_once;
}

/* The frame draws are the only readers of the reference viewport, so they alone feed the draw
 * digest. */
void Onscrn_WarmFontCache(float width, float height);
void Onscrn_WarmFontCache(float width, float height) {
    mix_value(&s_draw_hash, (int64_t)width);
    mix_value(&s_draw_hash, (int64_t)height);
}

void Hud_FitBegin(uint32_t width, uint32_t height);
void Hud_FitBegin(uint32_t width, uint32_t height) {
    mix_value(&s_draw_hash, width);
    mix_value(&s_draw_hash, height);
}

void OnScreen_GetImageDimensions(s32 resource, s32 frame, s32 *width, s32 *height);
void OnScreen_GetImageDimensions(s32 resource, s32 frame, s32 *width, s32 *height) {
    (void)resource;
    (void)frame;
    *width = 320;
    *height = 240;
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

int S_GameplayHold(bool held) {
    note("hold%d ", (int)held);
    return MOTECH_OK;
}

int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    (void)player;
    (void)strength;
    (void)milliseconds;
    return MOTECH_OK;
}

int S_MusicGain(float gain, uint32_t milliseconds) {
    (void)gain;
    (void)milliseconds;
    return MOTECH_OK;
}

int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)gain;
    (void)loop;
    note("music%u ", track);
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source;
    if (voice) {
        *voice = 1;
    }
    note("cue%u ", cue);
    return MOTECH_OK;
}

int S_EventState(uint32_t voice) {
    (void)voice;
    return 0;
}

void Sys_FrameRequestQuit(void) {
    s_quit_requests++;
}

/* The option reads ask the engine for its cvar registry and hand it to Sys_CvarInt, which never
 * looks at it: a zeroed block stands for the engine. */
static const void *s_pauseFighter; /* the record of the fighter in the pause bay */

void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record);
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record) {
    s_pauseFighter = record;
}

/** The sweep ends at once: what it leads to runs. */
int G_PauseSweep(MenuSweep sweep, PauseArrival *arrival) {
    (void)sweep;
    return arrival();
}

void G_PauseHoldBlack(void) {}

/** The sweep ends at once: the page it leads to opens. */
int G_PauseSweepTo(int page) {
    return UI_ScreenOpen(page);
}

MoTechEngine *Sys_Engine(void) {
    static max_align_t engine[1024];
    return (MoTechEngine *)(void *)engine;
}

int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *out) {
    (void)registry;
    *out = strcmp(name, "g_skipIntro") == 0 ? s_skip_intro : 0;
    return MOTECH_OK;
}

void Note_ProbeStatus(s32 port) {
    s_probed = s_probed * 10 + (int)port + 1;
}

void Frontend_RequestScreenMode(s32 value) {
    note("screenmode%d ", (int)value);
}

int Menu_IsQuickmatchMatch(void) {
    return s_quick;
}

int G_PauseStartQuickmatch(void) {
    s_quick = 1;
    return MOTECH_OK;
}

int Menu_ResolveMatchExitScreen(int screen) {
    return s_quick && screen == PAUSE_EXIT_MULTIPLAYER_SETUP ? PAUSE_EXIT_MAIN_MENU : screen;
}

int CL_QuickMatch_Roll(CL_QuickMatchSetup *setup, int (*arena_count)(int kind)) {
    (void)arena_count;
    *setup = (CL_QuickMatchSetup){.kind = 2, .arena = 1, .minutes = 5, .bots = 1};
    return 1;
}

int CL_QuickMatch_Shuffle(CL_QuickMatchSetup *setup, int (*arena_count)(int kind), int *humans) {
    *humans = 1;
    note("shuffle ");
    return CL_QuickMatch_Roll(setup, arena_count);
}

int CL_QuickMatch_Humans(void) {
    return 1;
}

void CL_QuickMatch_ClearIntroOverlay(void) {}

uint64_t Fake_EngineRngSeed(const MoTechEngine *engine) __asm__("__wrap_motech_engine_rng_seed");
uint64_t Fake_EngineRngSeed(const MoTechEngine *engine) {
    (void)engine;
    return 7;
}

/* One fixed demo: two bots, one view, the first weapon switch on alone. */
int CL_Attract_Roll(CL_AttractDraw *draw, uint64_t seed, int (*arena_count)(int kind),
                    int (*arena_level)(int kind, int arena)) {
    (void)seed;
    (void)arena_count;
    (void)arena_level;
    *draw = (CL_AttractDraw){.kind = 2, .bots = 2, .views = 1, .characters = {0, 3}, .weapons = {1}};
    return 1;
}

bool Rotation_Runs(void) {
    return s_cup;
}

bool Rotation_Next(void) {
    return s_stage_left;
}

bool Rotation_Leads(void) {
    return s_cup && s_stage_left;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    note("start ");
    BeginModeTransition(&g_gameSession, MODE_MATCH);
}

s32 Graphu64_NextRandom(void) {
    s_random = s_random * UINT64_C(6364136223846793005) + 1;
    return (s32)((s_random >> 33u) & 0x7fffffffu);
}

s32 Fighter_RosterRow(s32 key) {
    return key >= 0 && key < 32 ? key % 17 : -1;
}

unsigned char *ProfileStorage(void) {
    return s_profiles;
}

void Control_ResetControllerPak(struct ControllerProfile *profile) {
    profile->mode = 0;
}

static bool s_unheld_start; /* Start went down on a pad no player holds */

bool IN_ConsumeSpareStart(void) {
    const bool pressed = s_unheld_start;
    s_unheld_start = false;
    return pressed;
}

s32 Control_IsStartPressed(struct ControllerProfile *profile) {
    return (s_start_mask >> (unsigned)(profile - g_controllerProfiles)) & 1u ? 1 : 0;
}

static bool s_flight;    /* the camera that opens a match is still in the air */
static int s_flight_cuts; /* the times a press asked it to end */

/* Linker wraps: flow_stubs.c is shared with another test, which keeps its own idle flight. */
int flight_is_active(void) __asm__("__wrap_Cinema_IsSequenceActive");
int flight_is_active(void) {
    return s_flight ? 1 : 0;
}

void flight_cut(void) __asm__("__wrap_Cinema_RequestSequenceFade");
void flight_cut(void) {
    s_flight_cuts++;
}

/* The pool reset the boot runs leaves no player in the game. */
void Player_ResetMenuPool(void *menu);
void Player_ResetMenuPool(void *menu) {
    CPlayerPool *pool = menu;
    pool->m_ActiveList.head = nullptr;
    pool->m_TriangleSpin = 0;
}

/* The world draw of a match is what walks the players in the game, so their Start buttons are read
 * from here. */
void Scene_StepWorld(void *world);
void Scene_StepWorld(void *world) {
    (void)world;
    if (g_gameSession.mode == MODE_MATCH) {
        Player_UpdateWorldPlayers(&g_gameSession.menu[0]);
    }
}
void Scene_DrawWorld(void *world);
void Scene_DrawWorld(void *world) { (void)world; }
void Scene_FinishWorld(void *world);
void Scene_FinishWorld(void *world) { (void)world; }

void Scene_LoadLevelResources(void *world, s32 level, s32 flags);
void Scene_LoadLevelResources(void *world, s32 level, s32 flags) {
    (void)world;
    (void)flags;
    note("level%d ", (int)level);
}

static void match_begin(GameSession *session) {
    G_PauseStateReset();
    CGameStatus *status = &g_gameSettings.counters;
    status->m_GameTimeFifteenth = 0;
    status->m_GameTimeSeconds = 0;
    status->m_GameTimeMinutes = 0;
    status->m_GameTimeHours = 0;
}

/* One engine tick: the game step, the title step and the state the digest follows. */
static void tick(void) {
    Game_Tick(&g_gameSession, 1.0 / SIM_HZ);
    G_MenuTitleTick(MENU_STEP);
    G_ResultsFrameTick(MENU_STEP);
    mix_value(&s_flow_hash, g_gameSession.mode);
    mix_value(&s_flow_hash, g_gameSession.target);
    mix_value(&s_flow_hash, g_gameSession.phase);
    mix_value(&s_flow_hash, g_gameSession.simFrozen);
    s_flow_hash = mix(s_flow_hash, &g_gameSession.timer, sizeof g_gameSession.timer);
    s_flow_hash = mix(s_flow_hash, &g_gameSession.transitionTime, sizeof(f32));
    mix_value(&s_flow_hash, g_gameSettings.counters.transitionActive);
    mix_value(&s_flow_hash, (int64_t)g_gameSettings.counters.m_GameTimeSeconds);
    mix_value(&s_flow_hash, UI_ScreenTop(UI_LAYER_MENU));
}

/* A host that draws at its own rate: each of its frames runs the ticks that have come due. */
static uint32_t s_host_rate = 60;
static uint64_t s_host_frame, s_ticks_run;

static double host_clock(void *user) {
    (void)user;
    return s_host_seconds;
}

static void step(void) {
    while (s_host_frame * SIM_HZ / s_host_rate <= s_ticks_run) {
        s_host_frame++;
        s_host_seconds = (double)s_host_frame / (double)s_host_rate;
        const double due = (double)s_host_frame * SIM_HZ / s_host_rate;
        const double phase = due - (double)s_ticks_run;
        mix_value(&s_draw_hash, (int64_t)(phase * 1e6));
    }
    tick();
    s_ticks_run++;
}

static void steps(int count) {
    for (int i = 0; i < count; i++) {
        step();
    }
}

/* Ticks until the session stands in a mode with its fade done. */
static void settle(int mode) {
    for (int i = 0; i < 2000; i++) {
        step();
        if (g_gameSession.mode == mode && g_gameSession.phase == 0) {
            return;
        }
    }
    (void)fprintf(stderr, "mode %d phase %d, wanted mode %d\n", (int)g_gameSession.mode,
                  (int)g_gameSession.phase, mode);
    Test_Check(false, "the session settles");
}

/*
 * A process as the game starts it, over poisoned memory. The game keeps the session and the
 * settings in static storage, so the fields its boot reads and never writes are zeroed: the session
 * mode and transition time, the round counters and the seats. Everything else keeps the poison.
 */
static void boot(int poison) {
    memset(&g_gameSession, poison, sizeof g_gameSession);
    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    memset(&g_world, poison, sizeof g_world);
    g_gameSession.mode = 0;
    g_gameSession.transitionTime = 0;
    memset(&g_gameSettings.counters, 0, sizeof g_gameSettings.counters);
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    g_gameSettings.controllerMode = 0;
    g_gameSettings.local = 0;
    g_gameSettings.laps = 0;
    g_gameSettings.state = 0;
    g_world.frozen = 0;
    for (int i = 0; i < 128; i++) {
        g_joinPlayerNamesDefault[i].names = "SEAT";
    }
    for (int i = 0; i < 32; i++) {
        g_characterPortraitRecords[i].portrait = 100 + i;
    }
    s_screens.current = 0;
    g_screenManager = &s_screens;
    s_flow_hash = s_draw_hash = UINT64_C(14695981039346656037);
    g_sessionFrameMinimumFadeStep = 0.0f; /* as resident.c ships it */
    G_SequenceBegin();
    Game_ClockBind(host_clock, nullptr);
    Game_Boot(&g_gameSession);
}

static int act_title(int owner, MwuiActionKind kind, int id) {
    const MwuiAction action = {.kind = kind, .id = id};
    return G_MenuTitleAction(owner, &action);
}

static int act_pause(int owner, MwuiActionKind kind, int id) {
    const MwuiAction action = {.kind = kind, .id = id};
    return G_MenuPauseAction(owner, &action);
}

static int pick(int owner, int id) {
    return act_pause(owner, MWUI_ACT_ACTIVATE, id);
}

/* Presses through the logo and notice screens: port notice, first logo, memory notice, second logo,
 * title. The pak probe ahead of them takes no press. */
static void boot_presses(void) {
    static const int modes[] = {MODE_NOTICE, 1, 3, 4};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        settle(modes[i]);
        steps(4);
        G_BootPress();
    }
    settle(MODE_TITLE);
}

/* From the press page to the main menu, as a player presses. */
static void press_to_main(void) {
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS, "the press page is up");
    Test_Check(act_title(TITLE_OWNER_PRESS, MWUI_ACT_ACTIVATE, TITLE_ID_PRESS) == MOTECH_OK,
               "press is taken");
    for (int i = 0; i < 2000 && UI_ScreenTop(UI_LAYER_MENU) != TITLE_OWNER_MAIN; i++) {
        step();
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_MAIN, "the main menu opens");
    settle(MODE_TITLE);
}

static void seat_players(void) {
    memset(s_players, 0, sizeof s_players);
    memset(s_cameras, 0, sizeof s_cameras);
    for (int i = 0; i < PLAYERS; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].locked = 0;
        g_gameSettings.playerSettings[i].character = (s8)i;
        s_players[i].next = i + 1 < PLAYERS ? (void *)&s_players[i + 1] : nullptr;
        s_players[i].controller = &g_controllerProfiles[i];
        s_players[i].view = (void *)&s_cameras[i];
        s_players[i].health = 100;
        s_players[i].record = (void *)&g_gameSettings.playerSettings[i];
    }
    g_gameSession.menu[0].m_ActiveList.head = (void *)&s_players[0];
    g_gameSession.menu[0].m_TriangleSpin = 0;
}

/* Starts a match over no menu, as a screen that starts one leaves it. */
static void start_match(void) {
    s_depth[UI_LAYER_MENU] = 0;
    seat_players();
    Stage_StartConfiguredMatch();
    settle(MODE_MATCH);
    /* Entering a mode clears every port, so the match's own setup comes after it. */
    for (int i = 0; i < PLAYERS; i++) {
        g_controllerProfiles[i].mode = i + 1;
    }
    steps(8);
}

static void in_match(int poison) {
    boot(poison);
    boot_presses();
    press_to_main();
    start_match();
}

/* The Start button of one player for one built frame. */
static void press_start(unsigned mask) {
    s_start_mask = mask;
    steps(1);
    s_start_mask = 0;
}

static double match_seconds(void) {
    const CGameStatus *status = &g_gameSettings.counters;
    return (double)status->m_GameTimeMinutes * 900.0 + (double)status->m_GameTimeSeconds * 15.0 +
           (double)status->m_GameTimeFifteenth;
}

static int count_of(const char *entry) {
    int count = 0;
    for (const char *at = strstr(s_log, entry); at; at = strstr(at + 1, entry)) {
        count++;
    }
    return count;
}

/* Ticks until the session stands in a mode, its fade in still running. */
static void arrive(int mode) {
    for (int i = 0; i < 4000 && g_gameSession.mode != mode; i++) {
        step();
    }
    Test_Check(g_gameSession.mode == mode, "the boot screen comes up");
}

static void boot_reaches_the_title(void) {
    boot(0xA5);
    Test_Check(g_gameSession.mode == MODE_SWITCH && g_gameSession.target == 0 &&
                   g_gameSession.simFrozen == 0,
               "the boot starts in the mode switch toward the pak probe with the clock free");
    arrive(MODE_NOTICE);
    Test_Check(s_probed == 12345678, "the boot probes every port once");
    Test_Check(s_depth[UI_LAYER_MENU] == 0, "the probe opens no screen");
    boot_presses();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS, "the title shows the press page");
    Test_Check(menu_sweep_stage(MENU_COVER_MAIN) == MENU_SWEEP_IDLE &&
                   g_gameSettings.counters.transitionActive == 0,
               "the title starts clean");
    press_to_main();
    Test_Check(act_title(TITLE_OWNER_MAIN, MWUI_ACT_ACTIVATE, TITLE_ID_MAIN_ARCADE) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == PAGE_ARCADE,
               "Arcade opens its page");
}

/* A press on a logo screen before its step has been shown is dropped, so one press never skips two
 * screens. */
static void early_press_is_dropped(void) {
    boot(0x5A);
    G_BootPress();
    settle(MODE_NOTICE);
    steps(200);
    Test_Check(g_gameSession.mode == MODE_NOTICE, "a press before the first step leaves the port notice up");
    G_BootPress();
    G_BootPress();
    settle(1);
    steps(200);
    Test_Check(g_gameSession.mode == 1, "a double press moves one screen");
}

/* Left alone, the port notice fades in, holds as long as the first logo and fades out into it. */
static void port_notice_is_timed(void) {
    boot(0xA5);
    settle(MODE_NOTICE);
    settle(1);
    const int per_second = SIM_HZ;
    Test_Check(s_notice.first > 200 && s_notice.least == 0 && s_notice.last == 255,
               "the notice fades in from black, clears and fades out to black");
    Test_Check(s_notice.frames > 12 * per_second && s_notice.frames < 14 * per_second, "it holds twelve seconds");
}

/* Any key or button ends the port notice, and that press leaves the first logo up. */
static void port_notice_takes_any_press(void) {
    boot(0x5A);
    settle(MODE_NOTICE);
    steps(4);
    G_SequencePress(false, true);
    steps(4);
    Test_Check(g_gameSession.phase == 0, "no key leaves the notice up");
    G_SequencePress(true, false);
    settle(1);
    Test_Check(s_notice.frames < 3 * SIM_HZ, "a key ends the notice early");
    steps(200);
    Test_Check(g_gameSession.mode == 1, "the press that ended the notice leaves the first logo up");
}

/* Each boot screen leaves on a press of its second tick, and that one press ends no other screen. */
static void every_boot_screen_takes_one_press_at_once(void) {
    static const int modes[] = {MODE_NOTICE, 1, 3, 4, MODE_TITLE};
    boot(0xA5);
    for (size_t i = 0; i + 1 < sizeof modes / sizeof modes[0]; i++) {
        arrive(modes[i]);
        steps(1);
        G_SequencePress(true, false);
        steps(1);
        Test_Check(g_gameSession.phase == 2 && g_gameSession.target == modes[i + 1],
                   "a press leaves a boot screen with no minimum time");
        arrive(modes[i + 1]);
        steps(120);
        Test_Check(g_gameSession.mode == modes[i + 1], "one press moves one screen");
    }
}

/* A pad press reaches a boot screen through the latch alone, so it cannot end a screen a second time. */
static void boot_takes_no_second_press_path(void) {
    boot(0x5A);
    arrive(MODE_NOTICE);
    steps(1);
    G_SequencePress(true, false);
    arrive(1);
    steps(1);
    g_combinedControllerProfile.pressedButtons = 0x8000;
    steps(60);
    Test_Check(g_gameSession.mode == 1 && g_gameSession.phase != 2, "the pad state alone ends no boot screen");
    g_combinedControllerProfile.pressedButtons = 0;
}

static void skipped_intro_lands_on_main(void) {
    s_skip_intro = 1;
    boot(0xA5);
    settle(MODE_TITLE);
    steps(4);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_MAIN,
               "a skipped intro lands on the main menu");
    Test_Check(!G_SequenceEnterTake(), "the camera of the first match opens with no press");
    G_SequencePress(true, true);
    Test_Check(G_SequenceTake(),
               "a click ends the camera of the first match after a skipped intro");
}

/* A press page left alone starts the demo, which ends the boot sequence's hold on the press. */
static void idle_title_starts_the_demo(void) {
    boot(0xA5);
    boot_presses();
    s_random = 7;
    g_gameSettings.firstMultiplayerWeaponEnabled = 0;
    g_gameSettings.menuToggles[0] = 1;
    steps((int)(TITLE_ATTRACT_IDLE_SECONDS / 2.0 / MENU_STEP));
    Test_Check(g_gameSession.mode == MODE_TITLE &&
                   UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS &&
                   g_gameSettings.counters.transitionActive == 0,
               "half the wait leaves the title where it was");
    for (int i = 0; i < 4000 && g_gameSession.mode != MODE_MATCH; i++) {
        step();
    }
    Test_Check(g_gameSession.mode == MODE_MATCH && g_gameSettings.counters.transitionActive == 1,
               "the whole wait starts the demo");
    Test_Check(g_gameSettings.menuToggles[0] == 0 && g_gameSettings.firstMultiplayerWeaponEnabled == 1,
               "the demo plays its own weapon set");
    g_combinedControllerProfile.buttons = 0x8000;
    for (int i = 0; i < 6000 && g_gameSession.mode == MODE_MATCH; i++) {
        step();
    }
    g_combinedControllerProfile.buttons = 0;
    Test_Check(g_gameSession.mode != MODE_MATCH && g_gameSettings.firstMultiplayerWeaponEnabled == 0 &&
                   g_gameSettings.menuToggles[0] == 1,
               "the end of the demo gives the player's weapon set back");
}

/* The demo as the attract runner request starts it. */
static void start_demo(void) {
    boot(0xA5);
    boot_presses();
    press_to_main();
    s_depth[UI_LAYER_MENU] = 0;
    s_random = 7;
    Random_SetupRandomTeams();
    Test_Check(g_gameSettings.counters.transitionActive == 1, "the demo is marked");
    Stage_StartConfiguredMatch();
    for (int i = 0; i < 2000 && g_gameSession.mode != MODE_MATCH; i++) {
        step();
    }
    Test_Check(g_gameSession.mode == MODE_MATCH, "the demo plays");
}

static void check_clean_title(void) {
    settle(MODE_TITLE);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS,
               "the demo returns to the press page");
    Test_Check(g_gameSettings.counters.transitionActive == 0 && g_gameSession.simFrozen == 0 &&
                   menu_sweep_stage(MENU_COVER_MAIN) == MENU_SWEEP_IDLE,
               "no demo state is left over");
    press_to_main();
}

/* Ticks until the demo ends and gives the demo time it ended at. */
static float run_demo_out(void) {
    float last = 0;
    for (int i = 0; i < 6000 && g_gameSession.mode == MODE_MATCH; i++) {
        last = g_gameSession.transitionTime;
        step();
    }
    Test_Check(g_gameSession.mode != MODE_MATCH, "the demo ends");
    return last;
}

static void demo_button_abort(void) {
    start_demo();
    g_combinedControllerProfile.buttons = 0x8000;
    const float at = run_demo_out();
    g_combinedControllerProfile.buttons = 0;
    Test_Check(at >= 30.0f && at <= 31.0f,
               "a held button ends the demo once its first 30 units pass");
    check_clean_title();
}

static void demo_press_abort(void) {
    start_demo();
    steps(4);
    G_SequenceBegin();
    G_BootPress();
    const float at = run_demo_out();
    Test_Check(at < 30.0f, "a press of the open sequence ends the demo at once");
    check_clean_title();
}

static void demo_timeout_restarts_boot(void) {
    start_demo();
    const float at = run_demo_out();
    Test_Check(at > 674.0f && at <= 675.5f, "an untouched demo runs to its timeout");
    Test_Check(g_gameSession.target == 1 && g_gameSettings.counters.transitionActive == 0,
               "the timeout leaves for the first logo");
    /* The memory notice shows once a run, so the second boot goes from the first logo to the
     * second. */
    static const int modes[] = {1, 4};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        settle(modes[i]);
        steps(4);
        G_BootPress();
    }
    check_clean_title();
}

static void every_player_pauses(void) {
    in_match(0xA5);
    for (int player = 0; player < PLAYERS; player++) {
        static unsigned char before[offsetof(Shared_Game, counters)];
        memcpy(before, &g_gameSettings, sizeof before);
        s_log[0] = '\0';
        press_start(1u << (unsigned)player);
        Test_Check(G_MatchPaused() && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT &&
                       count_of("o1 ") == 1 && count_of("hold1 ") == 1,
                   "any player's Start opens the one pause bay");
        Test_Check(g_gameSession.simFrozen != 0 && s_players[player].selection == -1,
                   "the pausing player's menu state is reset");
        Test_Check(ConsoleFrame_Get()->up && s_pauseFighter == s_players[player].record,
                   "the console shows the player who paused");
        Test_Check(act_pause(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0) == MOTECH_OK &&
                       !G_MatchPaused() && !ConsoleFrame_Get()->up,
                   "Back resumes");
        Test_Check(g_gameSession.simFrozen == 0 &&
                       memcmp(before, &g_gameSettings, sizeof before) == 0,
                   "the resumed match keeps no trace of the pause");
        for (int i = 0; i < PLAYERS; i++) {
            Test_Check(g_controllerProfiles[i].mode == i + 1, "resume restores every port");
        }
        steps(8);
    }
}

/* A match of bots alone is paused by any pad from the view of the watched bot, however it was set up and whether that bot lives or
 * its view shows how it died, and any pad leaves it again. */
static void any_pad_pauses_bots_alone(void) {
    enum { WATCHED = 2 };
    in_match(0xA5);
    for (int i = 0; i < PLAYERS; i++) {
        s_players[i].computerControlled = 1;
        s_players[i].view = i == WATCHED ? (void *)&s_cameras[i] : nullptr;
    }
    for (int quick = 1; quick >= 0; quick--) {
        s_quick = quick;
        for (int pad = 0; pad < IN_PLAYERS; pad++) {
            const int health = s_players[WATCHED].health;
            s_players[WATCHED].health = pad % 2 ? 0 : health;
            s_cameras[WATCHED].overlay.kind = pad % 2 ? PLAYER_OVERLAY_KILLED : PLAYER_OVERLAY_NONE;
            s_log[0] = '\0';
            press_start(1u << (unsigned)pad);
            Test_Check(G_MatchPaused() && count_of("o1 ") == 1 && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT &&
                           s_pauseFighter == s_players[WATCHED].record,
                       "one pause bay shows the watched bot");
            Test_Check(act_pause(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0) == MOTECH_OK && !G_MatchPaused(),
                       "Back resumes");
            s_players[WATCHED].health = health;
            s_cameras[WATCHED].overlay.kind = PLAYER_OVERLAY_NONE;
            steps(8);
        }
    }
    g_gameSettings.counters.transitionActive = 1;
    s_log[0] = '\0';
    press_start(1);
    Test_Check(!G_MatchPaused() && count_of("o1 ") == 0, "a demo has no pause");
}

/* A pad that moves nobody pauses the match of the people, an idle port's and one no player holds. */
static void spare_pad_pauses_people(void) {
    enum { SPARE = IN_PLAYERS - 1 };
    static_assert(SPARE >= PLAYERS, "the last pad moves nobody here");
    in_match(0xA5);
    s_log[0] = '\0';
    press_start(1u << (unsigned)SPARE);
    Test_Check(G_MatchPaused() && count_of("o1 ") == 1, "the match stands");
    Test_Check(act_pause(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0) == MOTECH_OK && !G_MatchPaused(), "Back resumes");
    steps(8);
    s_unheld_start = true;
    press_start(0);
    Test_Check(G_MatchPaused() && !s_unheld_start, "a pad no player holds stops it too");
}

/* Start during the flight over the arena only cuts it short. The next Start opens the pause bay. */
static void start_cuts_the_flight_then_pauses(void) {
    static _Alignas(max_align_t) unsigned char flight_record[512]; /* a built frame reads the camera's time */
    in_match(0xA5);
    g_cinemaSequenceState = flight_record;
    s_flight = true;
    s_flight_cuts = 0;
    s_log[0] = '\0';
    press_start(1);
    Test_Check(s_flight_cuts == 1 && !G_MatchPaused() && count_of("o1 ") == 0,
               "Start in the flight ends the flight and opens no menu");
    s_flight = false;
    steps(8);
    press_start(1);
    Test_Check(G_MatchPaused() && count_of("o1 ") == 1 && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT,
               "the next Start opens the pause bay");
}

static void paused_match_holds(void) {
    in_match(0x5A);
    const double before = match_seconds();
    steps(40);
    Test_Check(match_seconds() > before, "a running match counts time");
    s_log[0] = '\0';
    press_start(0xFu);
    Test_Check(count_of("o1 ") == 1, "four Starts on one frame open one bay");
    const double held = match_seconds();
    press_start(0xFu);
    steps(120);
    Test_Check(match_seconds() == held && count_of("o1 ") == 1,
               "the clock stands and a second Start changes nothing");

    Test_Check(pick(PAUSE_SCREEN_ROOT, PAUSE_ROW_OPTIONS) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS,
               "Options opens over the bay");
    press_start(2);
    steps(40);
    Test_Check(G_MatchPaused() && match_seconds() == held &&
                   UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS,
               "the options page keeps the match held");
    Test_Check(UI_ScreenClose(PAUSE_PAGE_OPTIONS) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT,
               "leaving Options shows the bay again");

    static const struct {
        int row, screen;
    } confirmations[] = {{PAUSE_ROW_QUIT, PAUSE_SCREEN_QUIT}, {PAUSE_ROW_SKIP, PAUSE_SCREEN_SKIP}};
    for (size_t i = 0; i < 2; i++) {
        const int screen = confirmations[i].screen;
        Test_Check(pick(PAUSE_SCREEN_ROOT, confirmations[i].row) == MOTECH_OK &&
                       UI_ScreenTop(UI_LAYER_MENU) == screen,
                   "a confirmation opens");
        Test_Check(act_pause(screen, MWUI_ACT_FOCUS, PAUSE_ROW_YES) == MOTECH_OK &&
                       UI_ScreenTop(UI_LAYER_MENU) == screen,
                   "focusing Yes confirms nothing");
        Test_Check(pick(screen, PAUSE_ROW_NO) == MOTECH_OK &&
                       UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT && G_MatchPaused(),
                   "No goes back to the held match");
        Test_Check(pick(PAUSE_SCREEN_ROOT, confirmations[i].row) == MOTECH_OK &&
                       act_pause(screen, MWUI_ACT_BACK, 0) == MOTECH_OK &&
                       UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT && G_MatchPaused(),
                   "Back cancels too");
    }
    Test_Check(pick(PAUSE_SCREEN_ROOT, PAUSE_ROW_RESUME) == MOTECH_OK && !G_MatchPaused(),
               "Resume resumes");
    steps(40);
    Test_Check(match_seconds() > held && g_gameSession.mode == MODE_MATCH, "the match runs on");
}

static void pause_is_refused(void) {
    in_match(0xA5);
    s_log[0] = '\0';
    s_players[0].health = 0;
    s_cameras[1].overlay.kind = PLAYER_OVERLAY_KILLED;
    s_players[2].view = nullptr;
    press_start(7);
    Test_Check(!G_MatchPaused() && count_of("o1 ") == 0,
               "a dead player, a player with an overlay and a player with no view cannot pause");
    g_gameSettings.local = 1;
    g_gameSettings.counters.state = 1;
    press_start(8);
    Test_Check(!G_MatchPaused(), "a match that forbids the pause menu refuses it");
}

static void confirm_pause(int screen_row, int screen) {
    press_start(1);
    s_log[0] = '\0';
    Test_Check(pick(PAUSE_SCREEN_ROOT, screen_row) == MOTECH_OK &&
                   pick(screen, PAUSE_ROW_YES) == MOTECH_OK,
               "the confirmation is taken");
    Test_Check(!G_MatchPaused() && !ConsoleFrame_Get()->up && count_of("hold0 ") == 1,
               "the pause is over");
}

/* A cup stage or a Quickmatch shuffle starts the next match with none of the quit's teardown. */
static void skip_starts_the_next_match(int quick) {
    in_match(0xA5);
    s_quick = quick;
    s_cup = !quick;
    s_stage_left = 1;
    steps(40);
    confirm_pause(PAUSE_ROW_SKIP, PAUSE_SCREEN_SKIP);
    Test_Check(count_of("start ") == 1 && count_of("screenmode0 ") == 0 &&
                   UI_ScreenTop(UI_LAYER_MENU) == -1 && g_gameSession.mode == MODE_SWITCH,
               "the next match starts over no screen");
    settle(MODE_MATCH);
    Test_Check(match_seconds() < 40.0 && !G_MatchPaused(), "the next match starts its clock over");
    press_start(1);
    Test_Check(G_MatchPaused(), "the next match can pause");
}

static void cup_skip(void) {
    skip_starts_the_next_match(0);
}

static void quickmatch_shuffle(void) {
    skip_starts_the_next_match(1);
}

static void quit_leaves_for(int quick, int exit_screen) {
    in_match(0x5A);
    s_quick = quick;
    confirm_pause(PAUSE_ROW_QUIT, PAUSE_SCREEN_QUIT);
    Test_Check(g_gameSession.mode == MODE_TITLE && UI_ScreenTop(UI_LAYER_MENU) == exit_screen &&
                   s_depth[UI_LAYER_MENU] == 1 && count_of("screenmode0 ") == 1,
               "a quit tears the match down and leaves one screen");
    press_start(0xFu);
    steps(120);
    Test_Check(!G_MatchPaused() && UI_ScreenTop(UI_LAYER_MENU) == exit_screen,
               "Start after the quit does nothing");
}

static void quit_to_setup(void) {
    quit_leaves_for(0, PAUSE_EXIT_MULTIPLAYER_SETUP);
}

static void quickmatch_quit_to_main(void) {
    quit_leaves_for(1, PAUSE_EXIT_MAIN_MENU);
}

/* The main menu reached from a screen over a torn down match: Back sweeps to the title and press
 * returns. */
static void back_to_title_and_main(void) {
    s_depth[UI_LAYER_MENU] = 0;
    Test_Check(UI_ScreenOpen(TITLE_OWNER_MAIN) == MOTECH_OK, "the main menu");
    Test_Check(act_title(TITLE_OWNER_MAIN, MWUI_ACT_BACK, 0) == MOTECH_OK &&
                   act_title(TITLE_OWNER_MAIN, MWUI_ACT_BACK, 0) == MOTECH_OK &&
                   act_title(TITLE_OWNER_MAIN, MWUI_ACT_ACTIVATE, TITLE_ID_MAIN_QUIT) == MOTECH_OK,
               "input during the sweep is swallowed");
    for (int i = 0; i < 2000 && UI_ScreenTop(UI_LAYER_MENU) != TITLE_OWNER_PRESS; i++) {
        step();
    }
    settle(MODE_TITLE);
    Test_Check(s_quit_requests == 0, "a Quit pressed during the Back sweep does not quit");
    press_to_main();
}

static void full_loop(void) {
    boot(0xA5);
    boot_presses();
    press_to_main();
    for (int round = 0; round < 3; round++) {
        Test_Check(act_title(TITLE_OWNER_MAIN, MWUI_ACT_ACTIVATE, TITLE_ID_MAIN_ARCADE) ==
                       MOTECH_OK,
                   "Arcade");
        s_quick = 0;
        s_cup = 0;
        start_match();
        press_start(1);
        Test_Check(pick(PAUSE_SCREEN_ROOT, PAUSE_ROW_RESUME) == MOTECH_OK, "resume");
        steps(20);
        g_currentResultMode = (LevelGoal){.kind = 2};
        Frontend_InitMatchResultsMenu();
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) != PAGE_RESULTS,
                   "the sweep comes before the results");
        steps(SWEEP_STEPS(MENU_SWEEP_MATCH) + 1);
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAGE_RESULTS, "the results are up");
        press_start(1);
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAGE_RESULTS, "Start cannot pause the results");
        const MwuiAction back = {.kind = MWUI_ACT_BACK};
        const MwuiAction quit = {.kind = MWUI_ACT_ACTIVATE, .id = RESULTS_ROW_QUIT};
        const MwuiAction again = {.kind = MWUI_ACT_ACTIVATE, .id = RESULTS_ROW_ARENAS};
        const MwuiAction *leave = round == 0 ? &back : round == 1 ? &quit : &again;
        Test_Check(G_MenuResultsAction(PAGE_RESULTS, leave) == MOTECH_OK, "leave the results");
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == (round < 2 ? PAUSE_EXIT_MAIN_MENU : (int)MATCH_SCREEN_MAPS) &&
                       g_gameSession.mode == MODE_TITLE && !G_MatchPaused(),
                   "the results leave for the main menu or the map page over a torn down match");
        steps(10);
        back_to_title_and_main();
        Test_Check(s_depth[UI_LAYER_MENU] == 1 && g_gameSession.simFrozen == 0 &&
                       g_gameSettings.counters.transitionActive == 0 &&
                       menu_sweep_stage(MENU_COVER_MAIN) == MENU_SWEEP_IDLE && !ConsoleFrame_Get()->up,
                   "each loop ends in the same clean main menu");
    }
}

static void invalid_input_is_refused(void) {
    boot(0x5A);
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = 9999};
    Test_Check(Frontend_BeginTitleFade() == 0 && Frontend_BeginModeFade(MODE_TITLE) == 0,
               "no fade starts while the mode switches");
    boot_presses();
    Test_Check(G_MenuPauseAction(99, &action) == MOTECH_ERR_NOT_FOUND &&
                   G_MenuPauseAction(PAUSE_SCREEN_ROOT, nullptr) == MOTECH_ERR_INVALID &&
                   G_MenuResultsAction(99, &action) == MOTECH_ERR_NOT_FOUND &&
                   G_MenuResultsAction(PAGE_RESULTS, nullptr) == MOTECH_ERR_INVALID &&
                   G_MenuTitleAction(99, &action) == MOTECH_ERR_NOT_FOUND &&
                   G_MenuTitleAction(TITLE_OWNER_MAIN, nullptr) == MOTECH_ERR_INVALID &&
                   G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_ERR_INVALID,
               "unknown screens, rows and missing actions are refused");
    s_log[0] = '\0';
    /* The router sends a press to the page on top alone. */
    for (int i = 0; i < 20; i++) {
        if (UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS) {
            Test_Check(act_title(TITLE_OWNER_PRESS, MWUI_ACT_ACTIVATE, TITLE_ID_PRESS) == MOTECH_OK,
                       "a repeated press");
        }
        step();
    }
    steps(400);
    Test_Check(count_of("cut3.") == 1 && UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_MAIN,
               "twenty presses open one main menu once");
    Test_Check(Frontend_BeginTitleFade() == 1 && Frontend_BeginTitleFade() == 0,
               "a second fade is refused while one runs");
}

/* One input of the determinism matrix, and the digests it gives. */
typedef struct Input {
    int poison, width, height, player, leave;
    uint32_t rate;
} Input;

typedef struct Digest {
    uint64_t flow, draw;
} Digest;

static Digest run_input(const Input *input) {
    g_hudReferenceViewportWidth = 4;
    g_hudReferenceViewportHeight = 4;
    s_host_rate = input->rate;
    boot(input->poison);
    g_hudReferenceViewportWidth = input->width;
    g_hudReferenceViewportHeight = input->height;
    boot_presses();
    press_to_main();
    start_match();
    press_start(1u << (unsigned)input->player);
    Test_Check(pick(PAUSE_SCREEN_ROOT, PAUSE_ROW_OPTIONS) == MOTECH_OK, "options");
    steps(10);
    Test_Check(UI_ScreenClose(PAUSE_PAGE_OPTIONS) == MOTECH_OK &&
                   pick(PAUSE_SCREEN_ROOT, PAUSE_ROW_RESUME) == MOTECH_OK,
               "resume");
    if ((unsigned)input->player >= PLAYERS) {
        Test_Check(false, "the player of an input has a seat");
        return (Digest){s_flow_hash, s_draw_hash};
    }
    mix_value(&s_flow_hash, s_players[input->player].selection);
    mix_value(&s_flow_hash, input->player);
    steps(30);
    press_start(1);
    const int row = input->leave ? PAUSE_ROW_SKIP : PAUSE_ROW_QUIT;
    const int screen = input->leave ? PAUSE_SCREEN_SKIP : PAUSE_SCREEN_QUIT;
    s_cup = 1;
    s_stage_left = 1;
    Test_Check(pick(PAUSE_SCREEN_ROOT, row) == MOTECH_OK &&
                   pick(screen, PAUSE_ROW_YES) == MOTECH_OK,
               "leave");
    steps(200);
    return (Digest){s_flow_hash, s_draw_hash};
}

/* The digest the process of one input wrote into the folder of the matrix. */
static Digest digest_of(const char *folder, const Input *input) {
    char path[1024];
    Test_Text(path, sizeof path, "%s/%u-%d-%d-%d-%d-%u", folder, (unsigned)input->poison,
              input->width, input->height, input->player, input->leave, (unsigned)input->rate);
    Digest digest = {0};
    Test_FreshRead(path, &digest, sizeof digest);
    return digest;
}

static void determinism(const char *folder) {
    static const int sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const uint32_t rates[] = {37, 60, 144, 984};
    uint64_t draws[16];
    uint64_t flow = 0;
    int runs = 0;
    for (size_t s = 0; s < 4; s++) {
        for (size_t r = 0; r < 4; r++) {
            Input input = {0xA5, sizes[s][0], sizes[s][1], 0, 0, rates[r]};
            const Digest first = digest_of(folder, &input);
            input.poison = 0x5A;
            const Digest second = digest_of(folder, &input);
            Test_Check(first.flow == second.flow && first.draw == second.draw,
                       "the poison of memory does not reach the digests");
            Test_Check(flow == 0 || first.flow == flow,
                       "the flow is the same at every resolution and host rate");
            flow = first.flow;
            for (int i = 0; i < runs; i++) {
                Test_Check(draws[i] != first.draw, "each resolution and rate draws its own way");
            }
            draws[runs++] = first.draw;
        }
    }
    const Input others[] = {{0xA5, 640, 480, 3, 0, 60}, {0xA5, 640, 480, 0, 1, 60}};
    const uint64_t third = digest_of(folder, &others[0]).flow;
    const uint64_t fourth = digest_of(folder, &others[1]).flow;
    Test_Check(third != flow && fourth != flow && third != fourth,
               "another pausing player and another way out give other flows");
}

#define SCENARIO(name) {#name, name}

static const struct {
    const char *name;
    void (*run)(void);
} k_scenarios[] = {
    SCENARIO(boot_reaches_the_title),
    SCENARIO(early_press_is_dropped),
    SCENARIO(port_notice_is_timed),
    SCENARIO(port_notice_takes_any_press),
    SCENARIO(every_boot_screen_takes_one_press_at_once),
    SCENARIO(boot_takes_no_second_press_path),
    SCENARIO(skipped_intro_lands_on_main),
    SCENARIO(idle_title_starts_the_demo),
    SCENARIO(demo_button_abort),
    SCENARIO(demo_press_abort),
    SCENARIO(demo_timeout_restarts_boot),
    SCENARIO(every_player_pauses),
    SCENARIO(any_pad_pauses_bots_alone),
    SCENARIO(spare_pad_pauses_people),
    SCENARIO(start_cuts_the_flight_then_pauses),
    SCENARIO(paused_match_holds),
    SCENARIO(pause_is_refused),
    SCENARIO(cup_skip),
    SCENARIO(quickmatch_shuffle),
    SCENARIO(quit_to_setup),
    SCENARIO(quickmatch_quit_to_main),
    SCENARIO(full_loop),
    SCENARIO(invalid_input_is_refused),
};

/* Runs one input of the matrix and writes its digests: poison width height player leave rate file.
 */
static void run_one(char **words) {
    const Input input = {
        (int)strtol(words[0], nullptr, 10), (int)strtol(words[1], nullptr, 10),
        (int)strtol(words[2], nullptr, 10), (int)strtol(words[3], nullptr, 10),
        (int)strtol(words[4], nullptr, 10), (uint32_t)strtoul(words[5], nullptr, 10)};
    const Digest digest = run_input(&input);
    Test_FreshWrite(words[6], &digest, sizeof digest);
}

int main(int argc, char **argv) {
    const char *which = argc > 1 ? argv[1] : "";
    if (argc == 4 && strcmp(which, "determinism") == 0 && strcmp(argv[2], "check") == 0) {
        determinism(argv[3]);
        return EXIT_SUCCESS;
    }
    if (argc == 10 && strcmp(which, "determinism") == 0 && strcmp(argv[2], "run") == 0) {
        run_one(argv + 3);
        return EXIT_SUCCESS;
    }
    for (size_t i = 0; argc == 2 && i < sizeof k_scenarios / sizeof k_scenarios[0]; i++) {
        if (strcmp(which, k_scenarios[i].name) == 0) {
            k_scenarios[i].run();
            return EXIT_SUCCESS;
        }
    }
    (void)fprintf(stderr,
                  "usage: %s <scenario> | determinism run <poison> <width> <height> <player> "
                  "<leave> <rate> <file> | determinism check <folder>\n",
                  argv[0]);
    return EXIT_FAILURE;
}
