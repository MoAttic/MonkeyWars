/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Leaving the match results, each button for its own place: REMATCH plays the same match again, NEXT MATCH the next arena or Quickmatch,
 * ARENAS opens the map page and QUIT the main menu. Back presses the last button of the page. None of them saves. The match start notice
 * marks the match as the game does. The screen stack, the wipe and the calls of the buttons are stand ins that note their use. A button
 * that leads on whooshes and goes on behind the black of its sweep. QUIT and back sound nothing of their own: the pages that fold do. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/PAUSE_STATE.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/LEVEL_GOAL.H"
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


enum { NO_SCREEN = -1 };

/* The state the units read. */
struct Shared_Game g_gameSettings;
GameSession g_gameSession;

LevelGoal g_currentResultMode;
s32 g_selectedLevelId;

static int s_top, s_starts, s_releases, s_nexts, s_rematches, s_trials, s_cues, s_cue, s_roles_ended;
/** The rotation: whether one runs and has an arena left, and the match type and level the setup took up again. */
static bool s_rotates, s_leads;
static int s_type, s_level, s_setup_status;
static MatchState s_match;

/** The music of the pause is another unit's. */
void G_PauseMusicOptions(void) {}
void G_PauseMusicFade(void) {}
void G_PauseMusicMatch(void) {}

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

int UI_ScreenRefresh(int owner) {
    (void)owner;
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

int Setup_Return(int type, int level);
int Setup_Return(int type, int level) {
    s_type = type;
    s_level = level;
    return s_setup_status;
}

void G_RolesEnd(void);
void G_RolesEnd(void) {
    s_roles_ended++;
}

void CL_QuickMatch_ClearIntroOverlay(void);
void CL_QuickMatch_ClearIntroOverlay(void) {}

void G_PauseReleaseMatch(void) {
    s_releases++;
}

void Rotation_End(void);
void Rotation_End(void) {
    s_rotates = false;
}

bool Rotation_Runs(void);
bool Rotation_Runs(void) {
    return s_rotates;
}

bool Rotation_Leads(void);
bool Rotation_Leads(void) {
    return s_rotates && s_leads;
}

void Frontend_ReplayMatch(void);
void Frontend_ReplayMatch(void) {
    s_rematches++;
}

void Frontend_StartNextMatch(void);
void Frontend_StartNextMatch(void) {
    s_nexts++;
}

void Frontend_OpenControllerModeResults(void);
void Frontend_OpenControllerModeResults(void) {
    s_trials++;
}

void Achieve_SelectPostResultScreen(void);
void Achieve_SelectPostResultScreen(void) {
    Test_Check(false, "no trial preview is left");
}

/** The matches whose results open on screen 17. */
typedef enum Played { QUICK, BY_HAND, GAUNTLET, GAUNTLET_LAST, TWO_PLAYERS, PLAYED } Played;

/**
 * Starts a match, every one but a Quickmatch through the start notice, and ends it on the match results.
 * @param played The match.
 */
static void play(Played played) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    const bool quick = played == QUICK;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    s_starts = s_releases = s_nexts = s_rematches = s_trials = s_roles_ended = 0;
    s_type = s_level = -1;
    s_setup_status = MOTECH_OK;
    g_currentResultMode.kind = 2;
    g_selectedLevelId = 21;
    s_top = quick ? NO_SCREEN : PAUSE_SCREEN_START;
    Test_Check((quick ? G_PauseStartQuickmatch() : G_PauseStartAction(&accept)) == MOTECH_OK, "the match is entered");
    G_PauseStartTick(SWEEP_WHOLE);
    Test_Check(s_starts == 1 && s_top == NO_SCREEN, "the match starts and the notice closes");
    Test_Check(Menu_IsQuickmatchMatch() == quick, "the match knows whether Quickmatch started it");
    g_gameSettings.controllerMode = played == TWO_PLAYERS ? 2 : 0;
    s_rotates = played == GAUNTLET || played == GAUNTLET_LAST;
    s_leads = played == GAUNTLET;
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

/** Presses a button that leads on: one whoosh, the match stands until the sweep is black, and a second press during it does nothing. */
static void lead_on(int id) {
    act(MWUI_ACT_ACTIVATE, id);
    act(MWUI_ACT_ACTIVATE, id);
    Test_Check(s_cues == 1 && s_cue == 3715 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS, "it whooshes once and starts the sweep");
    Test_Check(s_releases == 0 && s_nexts == 0 && s_rematches == 0 && s_trials == 0 && s_top == RESULTS_OWNER_RESULTS,
               "the results stand until the sweep is black");
    G_PauseStartTick(SWEEP_WHOLE);
    Test_Check(s_releases == 1 && s_cues == 1, "the match ends behind the black");
    G_PauseStartTick(MENU_STEP);
}

/** QUIT and back leave every match for the main menu and a Trial of two players for its map, at once and with no sound. */
static void leave_at_once(void) {
    for (int played = 0; played < PLAYED; played++) {
        for (int pressed = 0; pressed < 2; pressed++) {
            play((Played)played);
            act(pressed ? MWUI_ACT_ACTIVATE : MWUI_ACT_BACK, pressed ? RESULTS_ROW_QUIT : 0);
            Test_Check(s_top == (played == TWO_PLAYERS ? 15 : PAUSE_EXIT_MAIN_MENU), "QUIT and back open one place");
            Test_Check(s_releases == 1 && s_cues == 0 && !s_rotates && s_roles_ended == 1 && s_nexts == 0 && s_rematches == 0,
                       "the match and its rotation end");
            Test_Check(Menu_IsQuickmatchMatch() == 0, "no later match counts as a Quickmatch");
        }
    }
}

/** Every button leads to its own place, and a button the match does not have answers nothing. */
static void buttons_lead_on(void) {
    static const int all[] = {RESULTS_ROW_CONTINUE, RESULTS_ROW_REMATCH, RESULTS_ROW_NEXT, RESULTS_ROW_ARENAS};
    static const bool has[PLAYED][4] = {[QUICK] = {false, false, true, false},
                                        [BY_HAND] = {false, true, false, true},
                                        [GAUNTLET] = {false, false, true, true},
                                        [GAUNTLET_LAST] = {false, false, false, true},
                                        [TWO_PLAYERS] = {true, false, false, false}};
    for (int played = 0; played < PLAYED; played++) {
        for (int i = 0; i < 4; i++) {
            play((Played)played);
            if (!has[played][i]) {
                const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = all[i]};
                Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &action) == MOTECH_ERR_NOT_FOUND && s_cues == 0 && s_releases == 0,
                           "a button of another match");
                continue;
            }
            lead_on(all[i]);
            Test_Check(s_trials == (i == 0) && s_rematches == (i == 1) && s_nexts == (i == 2), "one thing follows");
            if (i == 3) {
                Test_Check(s_top == MATCH_SCREEN_MAPS && s_type == 2 && s_level == 21 && !s_rotates,
                           "ARENAS opens the map page on the mode and the arena that were played");
            }
        }
    }
    play(BY_HAND);
    s_setup_status = MOTECH_ERR_NOT_FOUND;
    const MwuiAction arenas = {.kind = MWUI_ACT_ACTIVATE, .id = RESULTS_ROW_ARENAS};
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &arenas) == MOTECH_ERR_NOT_FOUND && s_releases == 0 && s_top == RESULTS_OWNER_RESULTS,
               "a mode no page has leaves the results as they stand");
}

int main(void) {
    leave_at_once();
    buttons_lead_on();

    play(QUICK);
    const MwuiAction stranger = {.kind = MWUI_ACT_ACTIVATE, .id = -1};
    const MwuiAction saves = {.kind = MWUI_ACT_ACTIVATE, .id = 1702}; /* the id SAVE had */
    const MwuiAction focus = {.kind = MWUI_ACT_FOCUS, .id = RESULTS_ROW_QUIT};
    const MwuiAction level = {.kind = MWUI_ACT_LEVEL, .id = RESULTS_ROW_QUIT};
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &stranger) == MOTECH_ERR_NOT_FOUND, "a row the page lacks");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &saves) == MOTECH_ERR_NOT_FOUND, "no button saves");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &focus) == MOTECH_OK, "focus alone does nothing");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, &level) == MOTECH_ERR_INVALID, "no slider on the page");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, nullptr) == MOTECH_ERR_INVALID, "no action");
    Test_Check(G_MenuResultsAction(NO_SCREEN, &focus) == MOTECH_ERR_NOT_FOUND, "a screen of another slice");
    Test_Check(s_top == RESULTS_OWNER_RESULTS && s_releases == 0 && s_nexts == 0,
               "a refused or idle action leaves the match and the page alone");
    return 0;
}
