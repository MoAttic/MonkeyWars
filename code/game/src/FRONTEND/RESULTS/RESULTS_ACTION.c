/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side actions of the declarative match results (17) and results model preview (18) screens.
 */
#include "PORT/MENU_SEAM.H"
#include "RESULTS_ACTION.h"

#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/PAKINTERFACE_SETSCREENPHASE.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"

extern void SmXlate_SwitchScreen(s32);
extern s32 Menu_ResolveMatchExitScreen(s32);
extern s32 ScenarioSetup_StartRandomCupStage(void);

/** Screen id the match setup page uses. */
enum { RESULTS_SCREEN_SETUP = 20, RESULTS_SCREEN_TRIALS = 15, RESULTS_SCREEN_PAK = 19 };

/** Random menu choice result that leaves a cup for the next stage. */
enum { RESULTS_CHOICE_CUP_LEAVE = 33 };

/** Whole milliseconds in one second. */
enum { RESULTS_MS_PER_SECOND = 1000 };

static int s_remaining_ms = -1;

/**
 * Starts the next game: the cup path leaves through the menu choice, a match path returns to setup or the trial page.
 * @return MOTECH_OK.
 */
static int results_next_game(void) {
    Results_PlayFlat(RESULTS_CUE_CONFIRM);
    if (g_gameSettings.controllerMode != 0) {
        SmXlate_SwitchScreen(RESULTS_SCREEN_TRIALS);
        return MOTECH_OK;
    }
    if (ScenarioSetup_StartRandomCupStage() == 0) {
        SmXlate_SwitchScreen(RESULTS_SCREEN_SETUP);
    }
    return MOTECH_OK;
}

/**
 * Leaves the results: a cup returns the leave choice, otherwise the exit screen of the match mode opens.
 * @return MOTECH_OK.
 */
static int results_exit(void) {
    Results_PlayFlat(RESULTS_CUE_CLICK);
    if (ScenarioSetup_IsCupSelected() == 1) {
        Random_SetMenuChoiceResult(RESULTS_CHOICE_CUP_LEAVE);
        return MOTECH_OK;
    }
    if (g_gameSettings.controllerMode == 0) {
        SmXlate_SwitchScreen(Menu_ResolveMatchExitScreen(RESULTS_SCREEN_SETUP));
    } else {
        SmXlate_SwitchScreen(RESULTS_SCREEN_TRIALS);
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
    case RESULTS_ROW_NEXT:
        return results_next_game();
    case RESULTS_ROW_PAK:
        Results_PlayFlat(RESULTS_CUE_CLICK);
        PAKInterface_SetScreenPhase(5);
        SmXlate_SwitchScreen(RESULTS_SCREEN_PAK);
        return MOTECH_OK;
    case RESULTS_ROW_EXIT:
        return results_exit();
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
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
        Results_PlayFlat(RESULTS_CUE_CLICK);
        return UI_ScreenClose(RESULTS_OWNER_PREVIEW);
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
        return owner == RESULTS_OWNER_RESULTS ? results_exit() : UI_ScreenClose(RESULTS_OWNER_PREVIEW);
    case MWUI_ACT_ACTIVATE:
        return owner == RESULTS_OWNER_RESULTS ? results_activate(action->id) : preview_activate(action->id);
    }
    return MOTECH_ERR_INVALID;
}

void G_ResultsCountdownBegin(int seconds) {
    s_remaining_ms = seconds < 0 ? -1 : seconds * RESULTS_MS_PER_SECOND;
    UI_ResultsCountdownSet(seconds);
    (void)UI_ScreenRefresh(RESULTS_OWNER_RESULTS);
}

int G_ResultsCountdownTick(uint32_t elapsed_ms) {
    if (s_remaining_ms < 0) {
        return 0;
    }
    s_remaining_ms -= (int)elapsed_ms;
    if (s_remaining_ms <= 0) {
        s_remaining_ms = -1;
        UI_ResultsCountdownSet(-1);
        (void)results_next_game();
        return 1;
    }
    const int whole = (s_remaining_ms + RESULTS_MS_PER_SECOND - 1) / RESULTS_MS_PER_SECOND;
    if (whole != UI_ResultsCountdownGet()) {
        UI_ResultsCountdownSet(whole);
        (void)UI_ScreenRefresh(RESULTS_OWNER_RESULTS);
    }
    return 0;
}
