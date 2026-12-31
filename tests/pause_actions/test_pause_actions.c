/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The game side of the pause menus, run for real against faked units. Each faked unit that matters
 * to the order of a skip or a quit writes its name into a log, and the test reads the log and the
 * session after one action.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "PORT/ARENA_ROTATION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/CHEATS.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/PAUSE_STATE.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "MENU/MENU_MODELS.H"
#include "MENU/PAUSELOADOUT.H"
#include "ui/screens/console_frame.h"
#include "ui/screens/console_page.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

#include "../test_check.h"
#include "../test_text.h"
#include <math.h>

Shared_Game g_gameSettings;
Shared_World g_world;
GameSession g_gameSession;
LevelGoal g_currentResultMode;

/** The session mode of a running match before an action. */
enum { MATCH_MODE = 13, TORN_DOWN_MODE = 8 };

static char s_log[256];
static int s_quick, s_cup, s_shuffle_answer, s_stage_answer;
static PauseArrival *s_owed;
static int s_sweep; /* what a sweep answers */
static int s_audio; /* what every music call answers: MOTECH_ERR_CONTRACT is a device that did not open */

/**
 * Appends one call to the log.
 * @param format The entry.
 */
static void note(const char *format, ...) {
    const size_t used = strlen(s_log);
    va_list args;
    va_start(args, format);
    Test_TextList(s_log + used, sizeof s_log - used, format, args);
    va_end(args);
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

/** The seat that paused and the archive picture of the first of its two items. */
enum { SEAT = 1, BADGE = 205 };

/** The player whose fighter the bay of the pause shows. */
static const Shared_PlayerSettingsRecord *s_fighter;
/** The player whose loadout the rack holds. */
static const Shared_PlayerSettingsRecord *s_loadout;

void Menu_ShowPauseFighter(const Shared_PlayerSettingsRecord *record) {
    s_fighter = record;
}

int UI_Options_GetPauseLoadout(const Shared_PlayerSettingsRecord *record, int *weapons_out, int max_weapons) {
    s_loadout = record;
    Test_Check(max_weapons == CONSOLE_FRAME_BADGES, "the pause asks for as many items as the console shows");
    weapons_out[0] = BADGE;
    weapons_out[1] = BADGE + 1;
    return 2;
}

int S_GameplayHold(bool held) {
    note("hold%d ", (int)held);
    return s_audio;
}

int S_MusicGain(float gain, uint32_t milliseconds) {
    note("gain%d/%u ", (int)gain, (unsigned)milliseconds);
    return s_audio;
}

int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    Test_Check(strength == 0.0f && milliseconds == 0u, "the pause only ever stops a motor");
    if (player == 0) {
        note("still ");
    }
    return MOTECH_OK;
}

int UI_ScreenOpen(int owner) {
    note("open%d ", owner);
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    note("close%d ", owner);
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

void Frontend_RequestScreenMode(s32 value) {
    note("screenmode%d ", (int)value);
}

int Frontend_ShuffleQuickmatch(void);
int Frontend_ShuffleQuickmatch(void) {
    note("shuffle ");
    return s_shuffle_answer;
}

/** The notice the game is asked to show. */
static int s_notice_kind = PAUSE_NOTICE_BOX;

/** No notice of this test leaves for its match. */
bool G_PauseNoticeLeaves(void) {
    return false;
}

int G_PauseNoticeKind(void) {
    return s_notice_kind;
}

s32 g_selectedLevelId;
static MatchState s_match;

MatchState *Match_StateGet(void) {
    return &s_match;
}

const char *G_TrialsName(void) {
    return "PROVING GROUNDS";
}

/** The pack names a level in small letters and fills the whole room it is given. */
void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);
void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity) {
    static const char longest[] = "a level with a name that is as long as the room for one, or longer";
    Test_Check(world == &g_world && capacity < PAUSE_PLACE_BYTES && (size_t)capacity < sizeof longest, "the name keeps its end");
    memset(name, 0, (size_t)capacity);
    memcpy(name, level == 7 ? "Water Temple" : longest, level == 7 ? sizeof "Water Temple" : (size_t)capacity);
}

static int s_seated_player;
static int s_second_player = -1; /* the other seat of a trial for two */

int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons) {
    Test_Check((player == s_seated_player || player == s_second_player) && max_weapons == CONSOLE_FRAME_BADGES,
               "the notice reads the loadout of the seated player");
    weapons_out[0] = BADGE;
    return 1;
}

int G_PauseSweepTo(int page) {
    note("sweep%d ", page);
    return MOTECH_OK;
}

/** The arrival a sweep still owes, and how the sweep runs: at once, unless a test steps it. */
int G_PauseSweep(MenuSweep sweep, PauseArrival *arrival) {
    note("whoosh%d/%d ", (int)MENU_SOUND_WHOOSH, (int)lround(menu_sweep_dark_seconds(sweep) * 30.0));
    s_owed = arrival;
    return s_sweep;
}

void G_PauseHoldBlack(void) {
    note("black ");
}

static uint32_t s_track; /* the track in force */

void G_MusicCut(void) {
    s_track = 0;
    note("cut ");
}

void G_MusicPlay(uint32_t track) {
    s_track = track;
    note("music%u ", (unsigned)track);
}

uint32_t G_MusicCurrent(void) {
    return s_track;
}

/** Ends the sweep: what it leads to runs behind the black. */
static int arrive(void) {
    PauseArrival *const arrival = s_owed;
    s_owed = nullptr;
    Test_Check(arrival != nullptr, "a sweep is on its way");
    return arrival();
}

int Menu_IsQuickmatchMatch(void) {
    return s_quick;
}

bool Rotation_Runs(void) {
    return s_cup;
}

bool Rotation_Next(void) {
    note("stage ");
    return s_stage_answer;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    note("start ");
}

void Scene_LoadLevelResources(void *world, s32 level, s32 flags);
void Scene_LoadLevelResources(void *world, s32 level, s32 flags) {
    (void)world;
    (void)level;
    (void)flags;
    note("release ");
}

void Pools_ResetActorPools(void *pools, s32 keep);
void Pools_ResetActorPools(void *pools, s32 keep) {
    (void)pools;
    (void)keep;
}

void Player_InitializePlayerPool(void *pool, s32 first, s32 second);
void Player_InitializePlayerPool(void *pool, s32 first, s32 second) {
    (void)pool;
    (void)first;
    (void)second;
}

s32 Cache_GetResourceActivityState(void);
s32 Cache_GetResourceActivityState(void) {
    return 1;
}

void Cache_SetResourceActivityState(unsigned int state);
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

void Control_SaveControllerSetup(void);
void Control_SaveControllerSetup(void) {}

void Control_RestoreControllerSetup(void);
void Control_RestoreControllerSetup(void) {}

void G_FrontendSetModeOne(int flag) {
    (void)flag;
}

int Menu_ResolveMatchExitScreen(int screen) {
    return s_quick ? PAUSE_EXIT_MAIN_MENU : screen;
}

int G_PauseStartAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

/* The rest of the settings unit's callees. No action of this test reaches an options row, a join
 * entry or a cheat. */
const OptRow *Options_RowFind(const char *cvar) {
    static const OptRow rows[] = {{.cvar = "g_bloodColor"}, {.cvar = "g_blood"}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i)
        if (strcmp(cvar, rows[i].cvar) == 0)
            return &rows[i];
    return nullptr;
}

static int s_row_index, s_blood_level = BLOOD_LEVEL_ORIGINAL;
int Options_RowIndex(const OptRow *row) {
    return strcmp(row->cvar, "g_blood") == 0 ? s_blood_level : s_row_index;
}

float Options_RowLevel(const OptRow *row) {
    (void)row;
    return 0.0f;
}

MoTechEngine *Sys_Engine(void) {
    return nullptr;
}

MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}

int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *out) {
    (void)registry;
    (void)name;
    *out = 0;
    return MOTECH_OK;
}

int Cheat_IsOn(int i) {
    (void)i;
    return 0;
}

void Cheat_Set(int i, int on) {
    (void)i;
    (void)on;
}

int Cheat_Need(int i) {
    (void)i;
    return 0;
}

int Cheat_Total(void) {
    return 0;
}

int Cheat_Locked(int i) {
    (void)i;
    return 1;
}

void Join_ResetJoinRequestEntries(void);
void Join_ResetJoinRequestEntries(void) {}

void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
void Join_RandomizeJoinRequestEntries(s32 count, s32 level) {
    (void)count;
    (void)level;
}

s32 Join_CountOpenPlayerSlots(void);
s32 Join_CountOpenPlayerSlots(void) {
    return 0;
}

s32 Join_CountUsedSlots(void);
s32 Join_CountUsedSlots(void) {
    return 0;
}

s32 Join_GetJoinRequestRank(void);
s32 Join_GetJoinRequestRank(void) {
    return 0;
}

void Random_SetMenuChoiceResult(s32 result);
void Random_SetMenuChoiceResult(s32 result) {
    (void)result;
}

/**
 * Starts one case on a paused running match with an empty log.
 * @param quick 1 for a Quickmatch match.
 * @param cup 1 with a cup selected.
 */
static void paused_match(int quick, int cup) {
    G_PauseStateReset();
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    s_log[0] = '\0';
    s_owed = nullptr;
    s_sweep = MOTECH_OK;
    s_quick = quick;
    s_cup = cup;
    s_shuffle_answer = 1;
    s_stage_answer = 0;
    g_gameSession.mode = MATCH_MODE;
}

/**
 * Sends one action to a pause screen.
 * @return The status of G_MenuPauseAction.
 */
static int act(int owner, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuPauseAction(owner, &action);
}

/** OPTIONS opens the one Options page over the bay with the clock stopped, and resuming starts the clock again. */
static void options_keeps_the_clock_stopped(void) {
    paused_match(0, 0);
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_ACTIVATE, PAUSE_ROW_OPTIONS, 0) == MOTECH_OK,
               "options opens");
    Test_Check(strcmp(s_log, "sweep20001 ") == 0, "the whoosh sweep leads to the Options page, the bay stays under it");
    Test_Check(g_gameSession.simFrozen == 1 && G_MatchPaused(), "the clock stands on the Options page");
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && !G_MatchPaused(),
               "leaving the bay runs the clock");

    s_log[0] = '\0';
    Test_Check(G_PauseOpen(&g_gameSettings.playerSettings[SEAT]) == MOTECH_OK && strcmp(s_log, "hold1 gain0/1000 still open1 ") == 0 && G_MatchPaused(),
               "opening the bay stops the clock and sounds nothing");

    s_log[0] = '\0';
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_ACTIVATE, PAUSE_ROW_RESUME, 0) == MOTECH_OK &&
                   strcmp(s_log, "hold0 gain1/1000 close1 ") == 0 && !G_MatchPaused(),
               "resuming lets the sounds go on once");
}

/**
 * Tells whether a node lies in a box.
 * @param node The node.
 * @param box The box.
 * @return True for the same place and size.
 */
static bool lies_in(const MwuiNode *node, MwuiCells box) {
    return node->cells.x == box.x && node->cells.y == box.y && node->cells.w == box.w && node->cells.h == box.h;
}

/**
 * Checks the left side of the console: a window on the turning fighter with a rack of framed slots, and one on the match.
 * @param bays The page of the bays.
 */
static void check_bays(const MwuiNode *bays) {
    const MwuiNode *node = bays->children;
    Test_Check(bays->child_count == CONSOLE_RACK_NODES + 2, "the console holds the two bays and the rack");
    Test_Check(node[0].kind == MWUI_VIEWPORT && node[0].window == 1 && lies_in(&node[0], (MwuiCells)CONSOLE_BAY_FIGHTER),
               "the upper bay is a window on the turning fighter");
    Test_Check(strcmp(node[1].text_key, UI_ART_RACK_LEFT_UPPER) == 0 && strcmp(node[2].text_key, "0205") == 0 &&
                   strcmp(node[3].text_key, "0206") == 0,
               "the steel rack beside it holds the two items");
    for (int slot = 4; slot <= CONSOLE_RACK_NODES; slot++) {
        Test_Check(node[slot].kind == MWUI_IMAGE && node[slot].text_key != nullptr, "a steel plate covers every other slot");
    }
    Test_Check(node[CONSOLE_RACK_NODES + 1].kind == MWUI_VIEWPORT && node[CONSOLE_RACK_NODES + 1].window == 1 &&
                   lies_in(&node[CONSOLE_RACK_NODES + 1], (MwuiCells)CONSOLE_BAY_ARENA),
               "the lower bay is a window on the match");
}

/**
 * Checks that every layer of the glass clears softly at the top and at the foot, as on every other console page.
 * @param glass The page of the glass.
 */
static void check_glass_ends(const MwuiNode *glass) {
    static const MwuiNode setup[] = {PAGE_SETUP_GLASS};
    const int layers = (int)(sizeof setup / sizeof setup[0]);
    Test_Check(glass->child_count == layers && glass->children[0].rock == 1, "the glass has the layers of a setup page, the rock first");
    for (int i = 0; i < layers; i++) {
        const MwuiSoft ends = glass->children[i].soft;
        Test_Check(glass->children[i].hold == setup[i].hold && (glass->children[i].grow.x > 0.0f) == (setup[i].hold != MWUI_HOLD_RIGHT),
                   "the left end of the glass gives way to a wider bay and the right end stays");
        Test_Check(ends.rows == (float)PAGE_SOFT_ROWS && ends.top == setup[i].soft.top && ends.bottom == setup[i].soft.bottom,
                   "a layer is soft at both ends over the rows of the other consoles");
        Test_Check(glass->children[i].cells.y >= ends.top && glass->children[i].cells.y + glass->children[i].cells.h <= ends.bottom,
                   "no layer reaches past the soft ends");
    }
}

/** The options pages of a paused match wear the console with the turning fighter and the loadout, and lose it with the pause. */
static void the_console_stands_with_the_pause(void) {
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 5, .text_key = "=ROW"}};
    static const MwuiNode panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
    paused_match(0, 0);
    ConsoleFrame_Set(nullptr);
    Test_Check(ConsoleFrame_Wrap(&panel) == &panel, "a page of the main menu wears no console");
    Test_Check(G_PauseOpen(&g_gameSettings.playerSettings[SEAT]) == MOTECH_OK, "the pause opens");
    const ConsoleFrame *frame = ConsoleFrame_Get();
    Test_Check(frame->up && frame->narrow && frame->fighters == 1 && frame->loadout[0].badges == 2 && frame->loadout[0].badge[1] == BADGE + 1 && s_fighter == &g_gameSettings.playerSettings[SEAT] &&
                   s_loadout == s_fighter,
               "the console holds the fighter and the loadout of the player who paused");
    const MwuiNode *framed = ConsoleFrame_Wrap(&panel);
    Test_Check(framed && framed != &panel && framed->kind == MWUI_PAGE && ConsoleFrame_Wrap(&panel) == framed,
               "a page of the pause stands on the glass and keeps its nodes over a rebuild");
    Test_Check(framed->black_surround == 1 && framed->chrome == PAGE_CHROME_SETUP, "it stands in the frame of the setup pages, black around");
    Test_Check(framed->square->consoles == 1 && framed->square->extra == 0, "its bays are narrow in every window");
    check_glass_ends(&framed->children[0]);
    check_bays(&framed->children[2]);
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && !ConsoleFrame_Get()->up && s_fighter == nullptr,
               "leaving the pause takes the console off and lets the fighter go");
    paused_match(0, 0);
    Test_Check(G_PauseOpen(&g_gameSettings.defaults) == MOTECH_OK && s_fighter == &g_gameSettings.defaults && s_loadout == s_fighter,
               "a lone player pauses with the default record");
    paused_match(1, 0);
    Test_Check(G_PauseOpen(&g_gameSettings.playerSettings[SEAT]) == MOTECH_OK && ConsoleFrame_Get()->up && s_fighter != nullptr,
               "the pause opens again");
    G_PauseReleaseMatch();
    Test_Check(!ConsoleFrame_Get()->up && s_fighter == nullptr, "a match that is torn down takes the console and the fighter off");
}

/** A turned blood color reaches the running match, and a row with no cvar changes nothing. */
static void rows_reach_the_match(void) {
    const OptRow blood = {.cvar = "g_bloodColor"};
    const OptRow amount = {.cvar = "g_blood"};
    const OptRow bare = {0};
    g_gameSettings.bloodMode = 1;
    Test_Check(G_OptionRowMirror(&bare) == MOTECH_OK && g_gameSettings.bloodMode == 1, "a row with no cvar is left alone");
    static const u8 modes[] = {BLOOD_RED, BLOOD_GREEN, BLOOD_NONE};
    for (s_row_index = 0; s_row_index < 3; s_row_index++) {
        Test_Check(G_OptionRowMirror(&blood) == MOTECH_OK && g_gameSettings.bloodMode == modes[s_row_index],
                   "the match takes the blood color of the label");
    }
    Test_Check(G_OptionRowMirror(&blood) == MOTECH_ERR_INVALID && g_gameSettings.bloodMode == BLOOD_NONE, "no such label");
    s_row_index = 1;
    for (s_blood_level = BLOOD_LEVEL_OFF; s_blood_level < BLOOD_LEVELS; s_blood_level++) {
        const u8 shown = s_blood_level == BLOOD_LEVEL_OFF ? BLOOD_NONE : BLOOD_GREEN;
        Test_Check(G_OptionRowMirror(&amount) == MOTECH_OK && g_gameSettings.bloodMode == shown,
                   "OFF takes the blood out of the match and the other levels show its color");
    }
    Test_Check(G_OptionRowMirror(&amount) == MOTECH_ERR_INVALID, "no such level");
    s_blood_level = BLOOD_LEVEL_ORIGINAL;
    s_row_index = 0;

    /* A preset lets the match follow every setting it wrote, and a setting with no row changes nothing. */
    static const OptPresetValue values[] = {{"no_row", "1"}, {"g_bloodColor", "0"}, {nullptr, nullptr}};
    const OptRow preset = {.kind = OPT_ROW_PRESET, .preset = values};
    g_gameSettings.bloodMode = BLOOD_GREEN;
    Test_Check(G_OptionRowMirror(&preset) == MOTECH_OK && g_gameSettings.bloodMode == BLOOD_RED, "the match follows a preset");
}

/** A Quickmatch skip shuffles, releases the level, closes the pause screens and starts, with no
 * quit state. */
static void quickmatch_skip(void) {
    paused_match(1, 0);
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the skip is taken");
    Test_Check(strcmp(s_log, "whoosh3715/11 ") == 0 && G_MatchPaused(), "the skip whooshes, and the match stands until the screen is black");
    s_log[0] = '\0';
    Test_Check(arrive() == MOTECH_OK && strcmp(s_log, "shuffle black hold0 gain1/1000 release close31 close32 close1 start ") == 0,
               "shuffle, release, close and start run in that order, with no screen mode and no "
               "setup screen");
    Test_Check(g_gameSession.mode == MATCH_MODE, "a skip never writes session mode 8");
    Test_Check(g_gameSession.simFrozen == 0, "the next match runs its clock");

    paused_match(1, 0);
    s_shuffle_answer = 0;
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK && arrive() == MOTECH_OK,
               "a refused shuffle lifts the black again");
    Test_Check(strcmp(s_log, "whoosh3715/11 shuffle ") == 0 && g_gameSession.mode == MATCH_MODE &&
                   g_gameSession.simFrozen == 1,
               "a refused shuffle leaves the match paused and whole");
}

/** A cup skip draws the next stage and starts it. A finished cup releases the match and opens the
 * setup screen. */
static void cup_skip(void) {
    paused_match(0, 1);
    s_stage_answer = 1;
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the skip is taken");
    Test_Check(arrive() == MOTECH_OK && strcmp(s_log, "whoosh3715/11 stage black hold0 gain1/1000 release close31 close32 close1 start ") == 0,
               "a cup skip starts a stage");
    Test_Check(g_gameSession.mode == MATCH_MODE, "a cup skip never writes session mode 8");

    paused_match(0, 0);
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the skip is taken");
    Test_Check(arrive() == MOTECH_OK && strcmp(s_log, "whoosh3715/11 stage release screenmode0 hold0 gain1/1000 close31 close32 close1 open20 ") == 0,
               "with no next stage the match is released and the setup screen opens");
    Test_Check(g_gameSession.mode == TORN_DOWN_MODE,
               "leaving for the setup screen tears the match down");
}

/**
 * Confirms a quit and checks that it whooshes over the standing match and leaves behind the black.
 * @param quick 1 for a Quickmatch.
 * @param after What the arrival calls.
 */
static void quits(int quick, const char *after) {
    paused_match(quick, 0);
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK, "the quit is taken");
    Test_Check(strcmp(s_log, "whoosh3715/11 cut music52 gain1/50 ") == 0,
               "one whoosh, its sweep and the menu music at full gain in place of the match's");
    Test_Check(g_gameSession.mode == MATCH_MODE && G_MatchPaused(), "the match stands paused under the sweep");
    s_log[0] = '\0';
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    Test_Check(s_log[0] == '\0', "the standing bay does not mute the menu music again");
    Test_Check(arrive() == MOTECH_OK && strcmp(s_log, after) == 0, "behind the black the match goes and the exit screen opens");
    Test_Check(g_gameSession.mode == TORN_DOWN_MODE && !G_MatchPaused(), "a quit writes mode 8");
}

/** A Quickmatch leaves for the Main Menu as every other match leaves for its own screen. */
static void quit(void) {
    quits(0, "release screenmode0 hold0 close31 close32 close1 open20 ");
    quits(1, "release screenmode0 hold0 close31 close32 close1 open3 ");
    paused_match(1, 0);
    s_sweep = MOTECH_ERR_NOT_FOUND;
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_ERR_NOT_FOUND &&
                   strcmp(s_log, "whoosh3715/11 ") == 0 && G_MatchPaused(),
               "a refused whoosh leaves the match and its music alone");
}

/** With no audio device open the pause bay still opens, and a quit still leaves for its exit screen. */
static void quit_without_an_audio_device(void) {
    s_audio = MOTECH_ERR_CONTRACT;
    paused_match(1, 0);
    Test_Check(G_PauseOpen(&g_gameSettings.playerSettings[SEAT]) == MOTECH_OK && G_MatchPaused(), "the pause opens in silence");
    quits(1, "release screenmode0 hold0 close31 close32 close1 open3 ");
    s_audio = MOTECH_OK;
}

/** A missing action and an owner that is no pause screen are refused and leave the match as it stands. */
static void strangers_are_refused(void) {
    paused_match(1, 0);
    Test_Check(G_MenuPauseAction(PAUSE_SCREEN_ROOT, nullptr) == MOTECH_ERR_INVALID, "no action");
    Test_Check(act(-1, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_ERR_NOT_FOUND, "no screen");
    Test_Check(s_log[0] == '\0' && g_gameSession.mode == MATCH_MODE && g_gameSession.simFrozen == 1,
               "a refusal calls nothing");
}

/** The notice of a trial carries the loadout of the first seated player, any other notice carries none. */
static void the_trial_notice_holds_the_loadout(void) {
    PauseView view = {0};
    g_gameSettings.playerSettings[0].enabled = 1;
    s_notice_kind = PAUSE_NOTICE_TRIAL;
    G_PauseSnapshot(&view);
    Test_Check(view.notice == PAUSE_NOTICE_TRIAL && view.fighters == 1 && view.narrow && view.loadout[0].badges == 1 &&
                   view.loadout[0].badge[0] == BADGE && view.loadout[1].badges == 0,
               "a trial has its rack, beside the narrow bay of its map");
    s_notice_kind = PAUSE_NOTICE_ARENA;
    G_PauseSnapshot(&view);
    Test_Check(view.fighters == 0 && view.loadout[0].badges == 0, "a match set up by hand has none");
    s_notice_kind = PAUSE_NOTICE_BOX;
    g_gameSettings.playerSettings[0].enabled = 0;
    s_seated_player = COM_SEAT_MAX - 1;
    g_gameSettings.playerSettings[s_seated_player].enabled = 1;
    s_notice_kind = PAUSE_NOTICE_TRIAL;
    G_PauseSnapshot(&view);
    Test_Check(view.loadout[0].badges == 1, "a player in the last seat has a rack");
    g_gameSettings.controllerMode = 2;
    g_gameSettings.playerSettings[0].enabled = 1;
    s_second_player = 0;
    G_PauseSnapshot(&view);
    Test_Check(view.fighters == 2 && view.narrow && view.loadout[0].badges == 1 && view.loadout[1].badges == 1,
               "a two player trial has a rack for each fighter, in narrow bays");
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    G_PauseSnapshot(&view);
    Test_Check(view.fighters == 1 && view.narrow, "a run for one has the narrow bays of its map");
    s_notice_kind = PAUSE_NOTICE_ARENA;
    G_PauseSnapshot(&view);
    Test_Check(!view.narrow, "a match set up by hand has none");
    g_gameSettings.controllerMode = 0;
    g_gameSettings.playerSettings[0].enabled = 0;
    s_second_player = -1;
    s_notice_kind = PAUSE_NOTICE_BOX;
    g_gameSettings.playerSettings[s_seated_player].enabled = 0;
    s_seated_player = 0;
}

/** Every kind of match names the place it is entered at in capitals. */
static void the_notice_names_the_place(void) {
    static const struct {
        int notice, entry;
        const char *place;
    } kinds[] = {{PAUSE_NOTICE_BOX, MATCH_ENTRY_ARENA, "WATER TEMPLE"},
                 {PAUSE_NOTICE_ARENA, MATCH_ENTRY_ARENA + 3, "BOTTLENECK"},
                 {PAUSE_NOTICE_GAUNTLET, MATCH_ENTRY_GAUNTLET, "THE GAUNTLET"},
                 {PAUSE_NOTICE_GAUNTLET, MATCH_ENTRY_RANDOM, "RANDOM ARENA"},
                 {PAUSE_NOTICE_TRIAL, MATCH_ENTRY_ARENA + 3, "PROVING GROUNDS"}};
    PauseView view;
    g_selectedLevelId = 7;
    Test_Text(s_match.arena, sizeof s_match.arena, "BOTTLENECK");
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        s_notice_kind = kinds[i].notice;
        s_match.entry = kinds[i].entry;
        memset(&view, 0x5A, sizeof view);
        G_PauseSnapshot(&view);
        Test_Check(strcmp(view.place, kinds[i].place) == 0, kinds[i].place);
    }
    s_notice_kind = PAUSE_NOTICE_BOX;
    g_selectedLevelId = 8;
    memset(&view, 0x5A, sizeof view);
    G_PauseSnapshot(&view);
    Test_Check(strlen(view.place) == PAUSE_PLACE_BYTES - 1 && strncmp(view.place, "A LEVEL WITH", 12) == 0, "a long name is kept to its room");
    g_selectedLevelId = 0;
    s_match = (MatchState){0};
}

/** What the session shows of the pause. */
static bool shows(int frozen, int bay, int motors_held) {
    return g_gameSession.simFrozen == frozen && g_gameSession.matchPaused == bay && g_gameSession.rumbleHeld == motors_held;
}

/** A local match freezes under the bay, holds its gameplay sounds and stops its motors, and resuming gives all back. */
static void a_local_pause_freezes_the_match(void) {
    G_PauseStateReset();
    s_log[0] = '\0';
    Test_Check(shows(0, 0, 0), "a running match");
    Test_Check(G_PauseOpen(&g_gameSettings.defaults) == MOTECH_OK && shows(1, 1, 1), "the bay freezes a local match");
    Test_Check(strcmp(s_log, "hold1 gain0/1000 still open1 ") == 0, "the gameplay sounds are held and the motors stop");
    s_log[0] = '\0';
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && shows(0, 0, 0), "the match runs again");
    Test_Check(strcmp(s_log, "hold0 gain1/1000 close1 ") == 0, "the gameplay sounds are released");
}

/** In a networked match the bay opens, the sounds are held and the motors stop, and the world runs on. */
static void a_networked_pause_does_not_freeze_the_world(void) {
    G_PauseStateReset();
    G_PauseSession(MOTECH_PAUSE_NETWORKED);
    s_log[0] = '\0';
    Test_Check(G_PauseOpen(&g_gameSettings.defaults) == MOTECH_OK && shows(0, 1, 1) && G_MatchPaused(),
               "the bay opens over a world that runs on");
    Test_Check(strcmp(s_log, "hold1 gain0/1000 still open1 ") == 0, "the local sounds and motors still stop");
    G_PauseSession(MOTECH_PAUSE_SOLO);
    Test_Check(shows(1, 1, 1), "a paused match that leaves the network freezes");
    G_PauseSession(MOTECH_PAUSE_NETWORKED);
    Test_Check(shows(0, 1, 1), "and runs again on joining one");
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && shows(0, 0, 0), "leaving the bay gives all back");
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, true);
    Test_Check(shows(0, 0, 1), "a lost focus never freezes a networked world");
}

/** A lost focus or an open console freezes a local match with no bay, and the clock waits for the last reason. */
static void every_reason_must_clear(void) {
    G_PauseStateReset();
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, true);
    Test_Check(shows(1, 0, 1) && !G_MatchPaused(), "a lost focus freezes with no bay");
    G_PauseReason(MOTECH_PAUSE_CONSOLE, true);
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, false);
    Test_Check(shows(1, 0, 1), "the console still holds the match");
    s_log[0] = '\0';
    G_PauseReason(MOTECH_PAUSE_CONSOLE, false);
    Test_Check(shows(0, 0, 0) && strcmp(s_log, "hold0 ") == 0, "the last reason releases it");
}

/** The game's own hold stands the clock for a dialog or the start notice and leaves sounds and motors alone. */
static void the_world_hold_is_no_pause(void) {
    G_PauseStateReset();
    s_log[0] = '\0';
    G_PauseWorldHold(true);
    Test_Check(shows(1, 0, 0) && s_log[0] == '\0', "the clock stands in full sound");
    G_PauseSession(MOTECH_PAUSE_NETWORKED);
    Test_Check(shows(1, 0, 0), "it is a rule of the game in every session");
    G_PauseWorldHold(false);
    Test_Check(shows(0, 0, 0), "and it lifts");
}

/** Clears the log and the music state, pauses a match that plays a track and opens its Options. */
static void options_over(uint32_t track) {
    paused_match(0, 0);
    s_track = track;
    G_PauseMusicOptions();
}

/** The Options play the menu music. Back on the bay the match's track stands muted, and Resume fades it in. */
static void options_play_the_menu_music(void) {
    options_over(9);
    Test_Check(strcmp(s_log, "cut music52 gain1/50 ") == 0, "the menu music takes the place of the match's, at full gain");
    s_log[0] = '\0';
    G_PauseMusicOptions();
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, true);
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, false);
    Test_Check(s_log[0] == '\0', "no tick, no second call and no lost focus changes it");
    G_PauseMusicFade();
    G_PauseMusicFade();
    Test_Check(strcmp(s_log, "gain0/1000 ") == 0 && s_track == MUSIC_TRACK_MENU, "it fades once on the way back");
    s_log[0] = '\0';
    G_PauseMusicMatch();
    G_PauseMusicMatch();
    Test_Check(strcmp(s_log, "cut music9 ") == 0, "the match's track returns once and stays muted");
    s_log[0] = '\0';
    G_PauseMusicFade();
    Test_Check(s_log[0] == '\0', "the bay has no menu music to fade");
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && strcmp(s_log, "hold0 gain1/1000 close1 ") == 0 &&
                   s_track == 9,
               "Resume fades the same track in");
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    s_log[0] = '\0';
    G_PauseMusicOptions();
    Test_Check(strcmp(s_log, "cut music52 gain1/50 ") == 0, "a second visit does it all again");
}

/** A pause that ends over the Options or on the way back leaves the match with its own track, heard. */
static void a_pause_that_ends_gives_the_track_back(void) {
    options_over(9);
    s_log[0] = '\0';
    G_PauseReason(MOTECH_PAUSE_MENU, false);
    Test_Check(strcmp(s_log, "hold0 cut music9 ") == 0, "the track returns at the full gain the Options had");
    options_over(9);
    G_PauseMusicFade();
    s_log[0] = '\0';
    G_PauseReason(MOTECH_PAUSE_MENU, false);
    Test_Check(strcmp(s_log, "hold0 cut music9 gain1/1000 ") == 0, "a fade under way turns round");
}

/** What the Options may not break: a silent match, a track the match starts meanwhile, a new session and no pause at all. */
static void the_track_of_the_match_wins(void) {
    options_over(0);
    G_PauseMusicFade();
    G_PauseMusicMatch();
    Test_Check(s_track == 0, "a match with no music gets its silence back");
    options_over(9);
    G_MusicPlay(MUSIC_TRACK_RETALIATION);
    s_log[0] = '\0';
    G_PauseReason(MOTECH_PAUSE_MENU, false);
    Test_Check(strcmp(s_log, "hold0 ") == 0 && s_track == MUSIC_TRACK_RETALIATION, "a track the match started stays");
    options_over(9);
    s_log[0] = '\0';
    G_PauseStateReset();
    Test_Check(strstr(s_log, "music") == nullptr, "a new session brings back no track of the one before");
    s_log[0] = '\0';
    G_PauseMusicOptions();
    Test_Check(s_log[0] == '\0', "with no match paused the Options leave the music alone");
}

/** With no audio device the pause and its Options still go through every state. */
static void options_without_an_audio_device(void) {
    s_audio = MOTECH_ERR_CONTRACT;
    options_play_the_menu_music();
    s_audio = MOTECH_OK;
}

int main(void) {
    options_play_the_menu_music();
    a_pause_that_ends_gives_the_track_back();
    the_track_of_the_match_wins();
    options_without_an_audio_device();
    a_local_pause_freezes_the_match();
    a_networked_pause_does_not_freeze_the_world();
    every_reason_must_clear();
    the_world_hold_is_no_pause();
    the_trial_notice_holds_the_loadout();
    the_notice_names_the_place();
    strangers_are_refused();
    options_keeps_the_clock_stopped();
    the_console_stands_with_the_pause();
    rows_reach_the_match();
    quickmatch_skip();
    cup_skip();
    quit();
    quit_without_an_audio_device();
    return 0;
}
