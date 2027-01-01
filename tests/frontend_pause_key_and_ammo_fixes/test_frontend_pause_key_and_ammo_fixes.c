/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Edge cases of the pause bay actions, the roster lookups and the ammunition tables.
 */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "COMMON/GAME_SESSION.H"
#include "PORT/ARENA_ROTATION.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/PAUSE_STATE.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "include_asm.h"
#include "motech/status.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

#include "test_check.h"


Shared_Game g_gameSettings;
Shared_World g_world;
GameSession g_gameSession;

/* ---- the units the pause actions call ---- */

static int s_calls;        /* every call that changes something outside the pause unit */
static int s_opened;       /* the last screen opened */
static int s_close_answer; /* what closing a screen answers */

_Noreturn void G_Fatal(const char *format, ...) {
    (void)fputs(format, stderr);
    exit(EXIT_FAILURE);
}

int UI_Options_GetPauseLoadout(const struct Shared_PlayerSettingsRecord *record, int *weapons_out,
                               int max_weapons) {
    (void)record;
    (void)weapons_out;
    (void)max_weapons;
    return 0;
}

/** The fighter in the pause bay is a picture, which no check here reads. */
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record);
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record) {
    (void)record;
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

static int s_hold_answer; /* what the mixer answers a hold */
static bool s_hold;       /* the hold it took last */

int S_GameplayHold(bool held) {
    s_calls++;
    if (s_hold_answer == MOTECH_OK) {
        s_hold = held;
    }
    return s_hold_answer;
}

int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    (void)player;
    (void)strength;
    (void)milliseconds;
    return MOTECH_OK;
}

static float s_music = 1.0f; /* the gain the mixer took last */

int S_MusicGain(float gain, uint32_t milliseconds) {
    (void)milliseconds;
    s_music = gain;
    return MOTECH_OK;
}

void G_MusicCut(void) {
    s_calls++;
}

void G_MusicPlay(uint32_t track) {
    (void)track;
    s_calls++;
}

void G_MusicOptions(bool open) {
    (void)open;
    s_calls++;
}

int UI_ScreenOpen(int owner) {
    s_opened = owner;
    s_calls++;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    (void)owner;
    s_calls++;
    return s_close_answer;
}

void Frontend_RequestScreenMode(s32 value) {
    (void)value;
    s_calls++;
}

int Frontend_ShuffleQuickmatch(void);
int Frontend_ShuffleQuickmatch(void) {
    s_calls++;
    return 1;
}

int Menu_IsQuickmatchMatch(void) {
    return 0;
}

bool Rotation_Runs(void) {
    return false;
}

bool Rotation_Next(void) {
    s_calls++;
    return false;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    s_calls++;
}

void Scene_LoadLevelResources(void *world, s32 level, s32 flags);
void Scene_LoadLevelResources(void *world, s32 level, s32 flags) {
    (void)world;
    (void)level;
    (void)flags;
    s_calls++;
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

int G_PauseMatchAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

int G_PauseRulesAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

int G_PauseStartAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

/* ---- pause actions ---- */

/**
 * Sends one action to a screen of a paused match, with the call count cleared first.
 * @return The status of G_MenuPauseAction.
 */
static int act(int owner, MwuiActionKind kind, int id) {
    const MwuiAction action = {.kind = kind, .id = id};
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    s_calls = 0;
    s_opened = -1;
    return G_MenuPauseAction(owner, &action);
}

/** A mixer with no room for the hold does not end the game: the match is paused and the next tick asks again. */
static void pause_waits_for_room_in_the_mixer(void) {
    G_PauseReason(MOTECH_PAUSE_MENU, false);
    s_hold_answer = MOTECH_ERR_FULL;
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    Test_Check(G_MatchPaused() && !s_hold, "the match pauses while the mixer has no room");
    s_hold_answer = MOTECH_OK;
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, false);
    Test_Check(s_hold, "the hold is taken once there is room");
    s_calls = 0;
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, false);
    Test_Check(s_calls == 0, "and is not asked for again");
    G_PauseReason(MOTECH_PAUSE_MENU, false);
    Test_Check(!s_hold, "the sounds go on with the match");
}

/** The installer of ROMs silences the music of the menus and of a pause, whatever opens or ends behind it, and gives it back. */
static void the_installer_holds_the_music(void) {
    G_PauseStateReset();
    Test_Check(s_music == 1.0f, "the menus play their music");
    G_PauseMusicHold(true);
    Test_Check(s_music == 0.0f, "the installer silences it");
    G_PauseStateReset();
    Test_Check(s_music == 0.0f, "a session that begins behind it is not heard");
    G_PauseMusicHold(false);
    Test_Check(s_music == 1.0f, "the close brings it back");
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    G_PauseMusicOptions();
    Test_Check(s_music == 1.0f, "the Options of a paused match play the menu music");
    G_PauseMusicHold(true);
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, true);
    Test_Check(s_music == 0.0f, "which the installer silences too");
    G_PauseMusicHold(false);
    Test_Check(s_music == 1.0f, "and gives back");
    G_PauseMusicMatch();
    G_PauseMusicHold(true);
    G_PauseMusicHold(false);
    Test_Check(s_music == 0.0f, "the pause bay stays silent after it");
    G_PauseStateReset();
}

/** The player holds the game with the bay, the console or another window. A hold of the game's own rules is no pause of the player. */
static void pause_stands_for_the_player_alone(void) {
    static const MoTechPauseReason reasons[] = {MOTECH_PAUSE_MENU, MOTECH_PAUSE_CONSOLE, MOTECH_PAUSE_FOCUS_LOST};
    G_PauseStateReset();
    Test_Check(!G_PauseStands(), "a new session runs");
    for (size_t i = 0; i < sizeof reasons / sizeof reasons[0]; i++) {
        G_PauseReason(reasons[i], true);
        Test_Check(G_PauseStands(), "each reason of the player holds the game");
        G_PauseReason(reasons[i], false);
    }
    G_PauseWorldHold(true);
    Test_Check(!G_PauseStands() && g_gameSession.simFrozen != 0, "a dialog of the game stops the clock alone");
    G_PauseWorldHold(false);
}

/** No action, a screen of another slice, a row that is not there and a kind that is not an
 * activation do nothing. */
static void pause_refuses_what_it_does_not_own(void) {
    static const int foreign[] = {INT_MIN, -1, 0, 2, 3, PAUSE_PAGE_OPTIONS, INT_MAX};
    static const int rows[] = {INT_MIN, -1, 0, PAUSE_ROW_RESUME - 1, PAUSE_ROW_QUIT + 1, INT_MAX};
    static const int owners[] = {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP};
    s_calls = 0;
    Test_Check(G_MenuPauseAction(PAUSE_SCREEN_ROOT, nullptr) == MOTECH_ERR_INVALID && s_calls == 0,
               "no action is refused");
    for (size_t i = 0; i < sizeof foreign / sizeof foreign[0]; i++) {
        Test_Check(act(foreign[i], MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_ERR_NOT_FOUND &&
                       s_calls == 0,
                   "a screen of another slice is refused");
    }
    for (size_t o = 0; o < sizeof owners / sizeof owners[0]; o++) {
        for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
            Test_Check(act(owners[o], MWUI_ACT_ACTIVATE, rows[i]) == MOTECH_OK && s_calls == 0 &&
                           G_MatchPaused(),
                       "a row that is not there does nothing");
        }
        Test_Check(act(owners[o], (MwuiActionKind)-1, PAUSE_ROW_YES) == MOTECH_OK && s_calls == 0 &&
                       G_MatchPaused(),
                   "a kind that is no activation does nothing");
    }
    /* A confirmation row sent to the root, or a root row sent to a confirmation, is a row that is
     * not there. */
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_OK &&
                   s_calls == 0,
               "the root has no yes row");
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_QUIT) == MOTECH_OK &&
                   s_calls == 0,
               "a confirmation has no quit row");
}

/** Every game mode, known or not, quits to a screen. A screen that is not open is fine and another
 * refusal stops it. */
static void pause_quits_from_any_mode(void) {
    static const struct {
        int mode, screen;
    } exits[] = {{0, PAUSE_EXIT_MULTIPLAYER_SETUP}, {1, PAUSE_EXIT_TRIAL_CATALOG},
                 {2, PAUSE_EXIT_TRIAL_MAP},         {3, PAUSE_EXIT_TRIAL_CATALOG},
                 {4, PAUSE_EXIT_TRIAL_CATALOG},     {5, 20020 /* a run that is over leaves for the list of the Trials */},
                 {6, PAUSE_EXIT_MULTIPLAYER_SETUP},
                 {-1, PAUSE_EXIT_MULTIPLAYER_SETUP}};
    s_close_answer = MOTECH_ERR_NOT_FOUND;
    for (size_t i = 0; i < sizeof exits / sizeof exits[0]; i++) {
        g_gameSettings.controllerMode = exits[i].mode;
        Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_OK &&
                       s_opened == exits[i].screen && !G_MatchPaused(),
                   "a quit leaves for the screen of its mode");
    }
    s_close_answer = MOTECH_ERR_NOMEM;
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_ERR_NOMEM &&
                   s_opened == -1,
               "a screen that will not close stops the exit and reports why");
    s_close_answer = MOTECH_OK;
}

int main(void) {
    G_PauseStateReset();
    pause_waits_for_room_in_the_mixer();
    pause_stands_for_the_player_alone();
    the_installer_holds_the_music();
    pause_refuses_what_it_does_not_own();
    pause_quits_from_any_mode();
    return 0;
}
