/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the declarative match results (17) and results model preview (18) screens: the snapshot of the
 * finished match, the row actions and the per frame step of the opening sweep and the screen 20 winner banner.
 */
#include <stdio.h>
#include <string.h>

#include "PORT/MENU_SEAM.H"
#include "RESULTS_ACTION.h"

#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/SCREEN_SWITCH.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"

extern char *Match_UpdateRankText(s32 index);

/** Screen id the match exit resolves from, the trial page and the Controller Pak page. */
enum { RESULTS_SCREEN_SETUP = 20, RESULTS_SCREEN_TRIALS = 15, RESULTS_SCREEN_PAK = 19 };

/** Random menu choice result that leaves a cup for the next stage. */
enum { RESULTS_CHOICE_CUP_LEAVE = 33 };

/** Bytes of the level name the pack holds, less the terminator. */
enum { RESULTS_LEVEL_BYTES = 63 };

/**
 * Totals one record of per opponent counters.
 * @param counters Eight counters, one per opponent slot.
 * @return The sum.
 */
static int results_sum(const u16 counters[8]) {
    int total = 0;
    for (int i = 0; i < 8; i++) {
        total += counters[i];
    }
    return total;
}

/**
 * Copies the finished match: the seated human players, the level name, the winner and the trial path.
 * The winner is the seat of the highest result score, and a shared highest score is no winner.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view) {
    int slots[RESULTS_MAX_SEATS];
    int best = -1;
    int tied = 0;

    memset(view, 0, sizeof *view);
    view->winner = -1;
    for (int slot = 0; slot < RESULTS_MAX_SEATS; slot++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
        if (!record->enabled || record->locked != 0) {
            continue;
        }
        ResultsSeat *seat = &view->seat[view->seats];
        slots[view->seats] = slot;
        (void)snprintf(seat->name, sizeof seat->name, "%s", (const char *)record->name);
        seat->rank = record->rank < RESULTS_RANK_COUNT ? record->rank : RESULTS_RANK_NONE;
        seat->kills = results_sum(record->killsNormal) + results_sum(record->killsSpecial);
        seat->deaths = results_sum(record->deathsNormal) + results_sum(record->deathsSpecial);
        if (best < 0 || record->resultScore > g_gameSettings.playerSettings[slots[best]].resultScore) {
            best = view->seats;
            tied = 0;
        } else if (record->resultScore == g_gameSettings.playerSettings[slots[best]].resultScore) {
            tied = 1;
        }
        view->seats++;
    }
    view->trial = g_gameSettings.controllerMode != 0;
    if (view->trial) {
        (void)snprintf(view->save, sizeof view->save, "%s", Achieve_TrialSaveText());
    }
    if (best >= 0 && !tied && view->seats > 1) {
        view->winner = best;
        (void)snprintf(view->status, sizeof view->status, "%s", Match_UpdateRankText(slots[best]));
    }
    /* The buffer Scene_LoadLevelResources filled with Scene_CopyLevelName when the level loaded. */
    memcpy(view->level, g_world.resources.levelNameBuffer, RESULTS_LEVEL_BYTES);
    view->level[RESULTS_LEVEL_BYTES] = '\0';
}

/**
 * Continues from the results: a trial returns to the trial page and a match opens the next quickmatch, the next cup stage
 * or the screen 20 results overlay.
 * @return MOTECH_OK.
 */
static int results_continue(void) {
    Results_PlayFlat(RESULTS_CUE_CONFIRM);
    G_PauseReleaseMatch();
    if (g_gameSettings.controllerMode != 0) {
        Frontend_OpenControllerModeResults();
    } else {
        Frontend_ContinueCupOrOpenResults();
    }
    return MOTECH_OK;
}

/**
 * Leaves the results: a cup returns the leave choice, otherwise the exit screen of the match mode opens.
 * @return MOTECH_OK.
 */
static int results_exit(void) {
    Results_PlayFlat(RESULTS_CUE_CONFIRM);
    if (ScenarioSetup_IsCupSelected() == 1) {
        Random_SetMenuChoiceResult(RESULTS_CHOICE_CUP_LEAVE);
        return MOTECH_OK;
    }
    G_PauseReleaseMatch();
    if (g_gameSettings.controllerMode == 0) {
        G_ScreenSwitch(Menu_ResolveMatchExitScreen(RESULTS_SCREEN_SETUP));
    } else {
        G_ScreenSwitch(RESULTS_SCREEN_TRIALS);
    }
    return MOTECH_OK;
}

/**
 * Handles one activated row of the results page.
 * @param id Row id from results_screens.h.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for an id the page does not hold.
 */
static int results_activate(int id) {
    switch (id) {
    case RESULTS_ROW_CONTINUE:
        return results_continue();
    case RESULTS_ROW_PAK:
        Results_PlayFlat(RESULTS_CUE_CONFIRM);
        G_ScreenSwitch(RESULTS_SCREEN_PAK);
        return MOTECH_OK;
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Leaves the one player results: ends the match under them and opens the screen that follows, the trial map.
 * @return MOTECH_OK.
 */
static int preview_leave(void) {
    Results_PlayFlat(RESULTS_CUE_CONFIRM);
    G_PauseReleaseMatch();
    Achieve_SelectPostResultScreen();
    return MOTECH_OK;
}

/**
 * Handles one activated row of the results model preview.
 * @param id Row id from results_screens.h.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for an id the page does not hold.
 */
static int preview_activate(int id) {
    switch (id) {
    case RESULTS_PREVIEW_ROW_CONTINUE:
    case RESULTS_PREVIEW_ROW_BACK:
        return preview_leave();
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Routes one solved menu action of screens 17 and 18.
 * @param owner Screen owner id, 17 or 18.
 * @param action Solved action from UI_ScreenInput.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for an unknown owner or row.
 */
int G_MenuResultsAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    if (owner != RESULTS_OWNER_RESULTS && owner != RESULTS_OWNER_PREVIEW) {
        return MOTECH_ERR_NOT_FOUND;
    }
    switch (action->kind) {
    case MWUI_ACT_NONE:
    case MWUI_ACT_FOCUS:
    case MWUI_ACT_ADJUST:
        return MOTECH_OK;
    case MWUI_ACT_BACK:
        return owner == RESULTS_OWNER_RESULTS ? results_exit() : preview_leave();
    case MWUI_ACT_ACTIVATE:
        return owner == RESULTS_OWNER_RESULTS ? results_activate(action->id) : preview_activate(action->id);
    }
    return MOTECH_ERR_INVALID;
}

void G_ResultsFrameTick(void) {
    if (ResultsSweep_Active()) {
        (void)ResultsSweep_Step();
        if (UI_ScreenRefresh(RESULTS_OWNER_RESULTS) != MOTECH_OK) {
            ResultsSweep_Reset();
        }
    }
    if (Match_ResultsOverlayActive()) {
        const int steps = Match_ResultsOverlayStep();
        if (steps & MATCH_RESULTS_STEP_VOICE) {
            (void)Results_PlayFlat(RESULTS_CUE_BANNER);
        }
        if (steps & MATCH_RESULTS_STEP_REFRESH) {
            (void)UI_ScreenRefresh(MATCH_SCREEN_SCENARIO);
        }
    }
}
