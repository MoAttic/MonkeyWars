/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Opens the results screens and picks the screen that follows them.
 */
#include <stdio.h>

#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/ui_screen.h"

/** Owner id of the one player results screen. */
constexpr int RESULTS_SCREEN = 18;
/** Owner id of the main menu. */
constexpr int RESULTS_NEXT_MAIN = 3;
/** Owner id of the character select. */
constexpr int RESULTS_NEXT_CHARACTER = 7;
/** Owner id of the trial catalog. */
constexpr int RESULTS_NEXT_CATALOG = 10;
/** First level id past the trials ladder. */
constexpr int RESULTS_LADDER_END = 35;

/**
 * Takes down the menu screen on top and opens another. Character select opens with the selection state its rows act on.
 * @param next Owner id to open.
 * @behavior A refused close or open is reported to stderr with the owner ids and the status.
 */
static void results_switch(int next) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    if (top >= 0) {
        const int closed = UI_ScreenClose(top);
        if (closed != MOTECH_OK) {
            (void)fprintf(stderr, "results: closing screen %d refused, status %d\n", top, closed);
            return;
        }
    }
    const int opened = next == RESULTS_NEXT_CHARACTER ? G_MenuOpenCharacterSelect() : UI_ScreenOpen(next);
    if (opened != MOTECH_OK) {
        (void)fprintf(stderr, "results: opening screen %d refused, status %d\n", next, opened);
    }
}

/**
 * Records the finished trial and sweeps to the one player results screen, which says how the save of the player went.
 */
void Achieve_OpenResultsFrontend(void) {
    (void)Achieve_RecordTrialResult();
    Awards_MatchEnd();
    G_ResultsOpen(RESULTS_SCREEN);
}

/**
 * Ends the roles of the match and opens the screen after the results. The main menu or character select
 * follows a human win of the final ladder level, the page its run names a match of a run, the trial catalog anything else.
 */
void Achieve_SelectPostResultScreen(void) {
    int next;
    CGameStatus *layout = &g_gameSettings.counters;
    G_RolesEnd();
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        next = TrialsFlow_NextPage();
    } else if (layout->humanWon == 1 && g_selectedLevelId >= RESULTS_LADDER_END) {
        next = g_gameSettings.controllerMode == 1 ? RESULTS_NEXT_CHARACTER : RESULTS_NEXT_MAIN;
    } else {
        next = RESULTS_NEXT_CATALOG;
    }
    results_switch(next);
}
