/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Leaving the match results: QUIT and back end a Quickmatch on the Main Menu, CONTINUE opens the next one, and a match set up
 * by hand goes back to its setup, also out of a cup. SAVE writes the players back and stays. The match start notice marks the match as the game does. The screen stack, the
 * wipe and the calls of the row actions are stand ins that note their use. CONTINUE whooshes and goes on behind the black of its
 * sweep. QUIT and back sound nothing of their own: the pages that fold do. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "TYPES.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/title_state.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include <math.h>

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

enum { NO_SCREEN = -1 };

/* The state the units read. */
struct Shared_Game g_gameSettings;
GameSession g_gameSession;

static int s_top, s_starts, s_releases, s_continues, s_wipe, s_saves, s_refreshes, s_cup, s_trials, s_cues;
static int s_cue, s_raised;
static MatchState s_match;

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)voice;
    Test_Check(cue != 0 && source != nullptr, "a cue names its source");
    s_cue = (int)cue;
    s_cues++;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? s_top : NO_SCREEN;
}

int UI_ScreenOpen(int owner) {
    s_top = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    if (owner == s_top) {
        s_top = NO_SCREEN;
    }
    return MOTECH_OK;
}

void UI_SceneClear(int layer) {
    (void)layer;
}

/** The page behind the black gives way at once. */
bool UI_SceneChanging(int layer) {
    (void)layer;
    return false;
}

void UI_SceneRaise(int layer, int events) {
    Test_Check(layer == UI_LAYER_MENU, "the page of the row sounds");
    s_raised = events;
}

int UI_ScreenRefresh(int owner) {
    s_refreshes += owner == RESULTS_OWNER_RESULTS;
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)owner;
    (void)how;
    return MOTECH_OK;
}

void UI_FadeBuilt(uint8_t alpha) {
    (void)alpha;
}

void MatchWipe_Start(MenuSweep sweep) {
    (void)sweep;
    s_wipe = 1;
}

int MatchWipe_Active(void) {
    return s_wipe;
}

/** The wipe ends on its first step. */
int MatchWipe_Step(double seconds) {
    (void)seconds;
    s_wipe = 0;
    return 1;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    s_starts++;
}

void Control_SetControllerMode(s32 mode) {
    (void)mode;
}

MatchState *Match_StateGet(void) {
    return &s_match;
}

void Menu_CloseArenaView(void) {}

void Setup_Release(void);
void Setup_Release(void) {}

/** What the card answers: the page names a refused one, so the row still answers. */
static int s_save_status = MOTECH_ERR_IO;

int Achieve_SavePlayers(void) {
    s_saves++;
    return s_save_status;
}

void CL_QuickMatch_ClearIntroOverlay(void);
void CL_QuickMatch_ClearIntroOverlay(void) {}

void G_PauseReleaseMatch(void) {
    s_releases++;
}

void ScenarioSetup_SetCupCategory(s32 value);
void ScenarioSetup_SetCupCategory(s32 value) {
    s_cup = value;
}

void Frontend_ContinueCupOrOpenResults(void);
void Frontend_ContinueCupOrOpenResults(void) {
    s_continues++;
}

void Frontend_OpenControllerModeResults(void);
void Frontend_OpenControllerModeResults(void) {
    s_trials++;
}

void Achieve_SelectPostResultScreen(void);
void Achieve_SelectPostResultScreen(void) {
    Test_Check(false, "no trial preview is left");
}

/**
 * Starts a match through the start notice and ends it on the match results.
 * @param quick 1 for a Quickmatch match, 0 for one set up by hand.
 */
static void play(int quick) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    s_starts = s_releases = s_continues = s_wipe = s_saves = s_refreshes = s_trials = 0;
    s_cup = 2; /* a cup with stages left */
    Menu_SetQuickmatchOptionsTransition(quick);
    s_top = PAUSE_SCREEN_START;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK, "the notice accepts");
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(s_starts == 1 && s_top == NO_SCREEN, "the match starts and the notice closes");
    Test_Check(Menu_IsQuickmatchMatch() == quick, "the match knows whether Quickmatch started it");
    s_top = RESULTS_OWNER_RESULTS;
    s_cues = 0;
}

/**
 * Takes one action on the match results.
 * @param kind The action.
 * @param id The row.
 */
static void act(MwuiActionKind kind, int id) {
    const MwuiAction action = {.kind = kind, .id = id};
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &action) == MOTECH_OK, "the results take the action");
}

/** Presses CONTINUE: one whoosh, the match stands until the sweep is black, and a second press during it does nothing. */
static void press_continue(void) {
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_CONTINUE);
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_CONTINUE);
    Test_Check(s_cues == 1 && s_cue == 3715 && s_wipe == 1, "CONTINUE whooshes once and starts the sweep");
    Test_Check(s_releases == 0 && s_continues == 0 && s_trials == 0 && s_top == RESULTS_OWNER_RESULTS,
               "the results stand until the sweep is black");
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(s_releases == 1 && s_cues == 1, "the match ends behind the black");
    G_PauseStartTick(SWEEP_FRAME);
}

int main(void) {
    play(1);
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_QUIT);
    Test_Check(s_top == PAUSE_EXIT_MAIN_MENU, "QUIT leaves a Quickmatch for the Main Menu");
    Test_Check(s_releases == 1 && s_continues == 0, "QUIT ends the match and opens no other");
    Test_Check(Menu_IsQuickmatchMatch() == 0, "no later match counts as a Quickmatch");

    play(1);
    act(MWUI_ACT_BACK, 0);
    Test_Check(s_top == PAUSE_EXIT_MAIN_MENU && s_releases == 1 && s_continues == 0, "back leaves as QUIT does");

    play(1);
    press_continue();
    Test_Check(s_continues == 1 && Menu_IsQuickmatchMatch() == 1, "CONTINUE goes on with another Quickmatch");

    play(0);
    press_continue();
    Test_Check(s_continues == 1, "CONTINUE of a match set up by hand sweeps the same way");

    play(0);
    g_gameSettings.controllerMode = 1;
    press_continue();
    Test_Check(s_trials == 1 && s_continues == 0, "and so does that of a two player trial");

    play(1);
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_QUIT);
    Test_Check(s_cues == 0, "QUIT covers nothing");

    play(0);
    act(MWUI_ACT_BACK, 0);
    Test_Check(s_top == PAUSE_EXIT_MULTIPLAYER_SETUP && s_releases == 1, "a match set up by hand goes back to its setup");

    play(0);
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_QUIT);
    Test_Check(s_top == PAUSE_EXIT_MULTIPLAYER_SETUP && s_cup == -1 && s_continues == 0, "QUIT ends a cup on the arena page");

    play(0);
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_SAVE);
    Test_Check(s_saves == 1 && s_refreshes == 1 && s_top == RESULTS_OWNER_RESULTS && s_releases == 0 && s_continues == 0,
               "SAVE writes the players back, shows how it went and stays on the results");
    Test_Check(s_raised == MWUI_EVENT_REFUSE, "a refused card is heard");
    s_save_status = MOTECH_OK;
    act(MWUI_ACT_ACTIVATE, RESULTS_ROW_SAVE);
    Test_Check(s_raised == MWUI_EVENT_TURN, "a save that went well sounds the turned row");

    play(1);
    const MwuiAction stranger = {.kind = MWUI_ACT_ACTIVATE, .id = -1};
    const MwuiAction focus = {.kind = MWUI_ACT_FOCUS, .id = RESULTS_ROW_QUIT};
    const MwuiAction level = {.kind = MWUI_ACT_LEVEL, .id = RESULTS_ROW_QUIT};
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &stranger) == MOTECH_ERR_NOT_FOUND, "a row the page lacks");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &focus) == MOTECH_OK, "focus alone does nothing");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &level) == MOTECH_ERR_INVALID, "no slider on the page");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, nullptr) == MOTECH_ERR_INVALID, "no action");
    Test_Check(G_MenuResultsAction(NO_SCREEN, &focus) == MOTECH_ERR_NOT_FOUND, "a screen of another slice");
    Test_Check(s_top == RESULTS_OWNER_RESULTS && s_releases == 0 && s_continues == 0 && s_saves == 0,
               "a refused or idle action leaves the match and the page alone");
    return 0;
}
