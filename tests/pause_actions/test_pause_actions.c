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
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/CHEATS.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "MENU/PAUSELOADOUT.H"
#include "ui/screens/console_frame.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

#include "../test_check.h"

Shared_Game g_gameSettings;
Shared_World g_world;
GameSession g_gameSession;
LevelGoal g_currentResultMode;

/** The session mode of a running match before an action. */
enum { MATCH_MODE = 13, TORN_DOWN_MODE = 8 };

static char s_log[256];
static int s_quick, s_cup, s_shuffle_answer, s_stage_answer;
static int s_audio; /* what every music call answers: MOTECH_ERR_CONTRACT is a device that did not open */

/**
 * Appends one call to the log.
 * @param format The entry.
 */
static void note(const char *format, ...) {
    const size_t used = strlen(s_log);
    va_list args;
    va_start(args, format);
    (void)vsnprintf(s_log + used, sizeof s_log - used, format, args);
    va_end(args);
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

/** The archive pictures of the seat that paused: its portrait and the first of its two items. */
enum { PORTRAIT = 26, BADGE = 205 };

int UI_Options_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons) {
    Test_Check(max_weapons == CONSOLE_FRAME_BADGES, "the pause asks for as many items as the console shows");
    *portrait_out = PORTRAIT;
    weapons_out[0] = BADGE;
    weapons_out[1] = BADGE + 1;
    return 2;
}

int S_MusicFade(float gain, uint32_t milliseconds) {
    (void)milliseconds;
    note("gain%.0f ", (double)gain);
    return s_audio;
}

int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)track;
    (void)gain;
    (void)loop;
    return s_audio;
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

int G_PauseNoticeKind(void) {
    return PAUSE_NOTICE_BOX;
}

int Menu_IsQuickmatchMatch(void) {
    return s_quick;
}

s32 ScenarioSetup_IsCupSelected(void) {
    return s_cup;
}

s32 ScenarioSetup_StartRandomCupStage(void);
s32 ScenarioSetup_StartRandomCupStage(void) {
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
    return screen;
}

int G_PauseStartAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

/* The rest of the settings unit's callees. No action of this test reaches an options row, a join
 * entry or a cheat. */
const OptPage *Options_PageFind(int owner) {
    (void)owner;
    return nullptr;
}

int Options_RowIndex(const OptRow *row) {
    (void)row;
    return 0;
}

float Options_RowLevel(const OptRow *row) {
    (void)row;
    return 0.0f;
}

int Options_RowAdjust(const OptRow *row, int delta) {
    (void)row;
    (void)delta;
    return MOTECH_OK;
}

int Options_RowSetLevel(const OptRow *row, float level) {
    (void)row;
    (void)level;
    return MOTECH_OK;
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
    s_log[0] = '\0';
    s_quick = quick;
    s_cup = cup;
    s_shuffle_answer = 1;
    s_stage_answer = 0;
    g_gameSession.mode = MATCH_MODE;
    g_gameSession.clockPaused = 1;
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
    Test_Check(strcmp(s_log, "open20001 ") == 0, "the Options page opens over the bay, which stays under it");
    Test_Check(g_gameSession.clockPaused == 1 && G_MatchPaused(), "the clock stands on the Options page");
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && !G_MatchPaused(),
               "leaving the bay runs the clock");

    s_log[0] = '\0';
    Test_Check(G_PauseOpen() == MOTECH_OK && strcmp(s_log, "gain0 open1 ") == 0 && G_MatchPaused(),
               "opening the bay stops the clock");
}

/** The options pages of a paused match wear the console with the portrait and the loadout, and lose it with the pause. */
static void the_console_stands_with_the_pause(void) {
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 5, .text_key = "=ROW"}};
    static const MwuiNode panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
    paused_match(0, 0);
    ConsoleFrame_Set(nullptr);
    Test_Check(ConsoleFrame_Wrap(&panel) == &panel, "a page of the main menu wears no console");
    Test_Check(G_PauseOpen() == MOTECH_OK, "the pause opens");
    const ConsoleFrame *frame = ConsoleFrame_Get();
    Test_Check(frame->up && !frame->turning && frame->portrait == PORTRAIT && frame->badges == 2 && frame->badge[1] == BADGE + 1,
               "the console holds the portrait and the loadout of the player who paused");
    const MwuiNode *framed = ConsoleFrame_Wrap(&panel);
    Test_Check(framed && framed != &panel && framed->kind == MWUI_PAGE && ConsoleFrame_Wrap(&panel) == framed,
               "a page of the pause stands on the glass and keeps its nodes over a rebuild");
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && !ConsoleFrame_Get()->up,
               "leaving the pause takes the console off");
    paused_match(1, 0);
    Test_Check(G_PauseOpen() == MOTECH_OK && ConsoleFrame_Get()->up, "the pause opens again");
    G_PauseReleaseMatch();
    Test_Check(!ConsoleFrame_Get()->up, "a match that is torn down takes the console off");
}

/** A turned blood color reaches the running match, and a row with no cvar changes nothing. */
static void rows_reach_the_match(void) {
    const OptRow blood = {.cvar = "g_bloodColor"};
    const OptRow bare = {0};
    g_gameSettings.bloodMode = 1;
    Test_Check(G_OptionRowMirror(&bare) == MOTECH_OK && g_gameSettings.bloodMode == 1, "a row with no cvar is left alone");
    Test_Check(G_OptionRowMirror(&blood) == MOTECH_OK && g_gameSettings.bloodMode == 0, "the match takes the blood color");
}

/** A Quickmatch skip shuffles, releases the level, closes the pause screens and starts, with no
 * quit state. */
static void quickmatch_skip(void) {
    paused_match(1, 0);
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the skip is taken");
    Test_Check(strcmp(s_log, "shuffle release gain1 close31 close32 close1 start ") == 0,
               "shuffle, release, close and start run in that order, with no screen mode and no "
               "setup screen");
    Test_Check(g_gameSession.mode == MATCH_MODE, "a skip never writes session mode 8");
    Test_Check(g_gameSession.clockPaused == 0, "the next match runs its clock");

    paused_match(1, 0);
    s_shuffle_answer = 0;
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_ERR_CONTRACT,
               "a refused shuffle is a contract failure");
    Test_Check(strcmp(s_log, "shuffle ") == 0 && g_gameSession.mode == MATCH_MODE &&
                   g_gameSession.clockPaused == 1,
               "a refused shuffle leaves the match paused and whole");
}

/** A cup skip draws the next stage and starts it. A finished cup releases the match and opens the
 * setup screen. */
static void cup_skip(void) {
    paused_match(0, 1);
    s_stage_answer = 1;
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the skip is taken");
    Test_Check(strcmp(s_log, "stage release gain1 close31 close32 close1 start ") == 0,
               "a cup skip starts a stage");
    Test_Check(g_gameSession.mode == MATCH_MODE, "a cup skip never writes session mode 8");

    paused_match(0, 0);
    Test_Check(act(PAUSE_SCREEN_SKIP, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the skip is taken");
    Test_Check(strcmp(s_log, "stage release screenmode0 gain1 close31 close32 close1 open20 ") == 0,
               "with no next stage the match is released and the setup screen opens");
    Test_Check(g_gameSession.mode == TORN_DOWN_MODE,
               "leaving for the setup screen tears the match down");
}

/** A confirmed quit still releases the match and writes session mode 8. */
static void quit(void) {
    paused_match(1, 0);
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the quit is taken");
    Test_Check(strcmp(s_log, "release screenmode0 gain1 close31 close32 close1 open20 ") == 0,
               "a quit releases the match and opens its exit screen");
    Test_Check(g_gameSession.mode == TORN_DOWN_MODE && g_gameSession.clockPaused == 0,
               "a quit writes mode 8");
}

/** With no audio device open the pause bay still opens, and a quit still leaves for its exit screen. */
static void quit_without_an_audio_device(void) {
    s_audio = MOTECH_ERR_CONTRACT;
    paused_match(1, 0);
    Test_Check(G_PauseOpen() == MOTECH_OK && G_MatchPaused(), "the pause opens in silence");
    s_log[0] = '\0';
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_ACTIVATE, PAUSE_ROW_QUIT, 0) == MOTECH_OK &&
                   act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES, 0) == MOTECH_OK,
               "the quit is taken in silence");
    Test_Check(strcmp(s_log, "open31 release screenmode0 gain1 close31 close32 close1 open20 ") == 0,
               "a quit in silence releases the match and opens its exit screen");
    Test_Check(g_gameSession.mode == TORN_DOWN_MODE && g_gameSession.clockPaused == 0,
               "a quit in silence tears the match down");
    s_audio = MOTECH_OK;
}

int main(void) {
    options_keeps_the_clock_stopped();
    the_console_stands_with_the_pause();
    rows_reach_the_match();
    quickmatch_skip();
    cup_skip();
    quit();
    quit_without_an_audio_device();
    return 0;
}
