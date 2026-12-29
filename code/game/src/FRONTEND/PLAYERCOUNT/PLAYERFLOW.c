/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Leads through the three screens that choose the players of Quickmatch, Create Match and the Trials. See PLAYER_FLOW.H.
 */
#include "PORT/PLAYER_FLOW.H"

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Frontend_StartQuickmatchPlayers(int humans, int bots);

/** The play mode of a match. Every other one that chooses players is a Trial. */
static constexpr int FLOW_PLAY_MODE_MATCH = 0;

/** What the players are chosen for, and the controller whose pak a Trial for one player reads. */
static PlayerFlowMode s_mode = PLAYER_FLOW_MATCH;
static int s_slot;

/**
 * Finds the mode of the play mode in force. Quickmatch has no page after Screen 2, so nothing leads back to it.
 * @return PLAYER_FLOW_MATCH or PLAYER_FLOW_TRIAL.
 */
static PlayerFlowMode mode_in_force(void) {
    return g_gameSettings.controllerMode == FLOW_PLAY_MODE_MATCH ? PLAYER_FLOW_MATCH : PLAYER_FLOW_TRIAL;
}

/**
 * Hands the two screens the limits of a mode and the count its last match had.
 * @param mode The mode.
 * @return MOTECH_OK or the refusal of the list of the Trials.
 */
static int choose_for(PlayerFlowMode mode) {
    HeadcountChoice *choice = Headcount_Choice();
    s_mode = mode;
    if (mode == PLAYER_FLOW_TRIAL) {
        return G_TrialsSeats(choice);
    }
    const Headcount last = Match_StateGet()->count;
    choice->limits = Headcount_MatchLimits();
    choice->count = Headcount_Split(&choice->limits, last.humans + last.bots, last.humans);
    return MOTECH_OK;
}

/**
 * Puts one page in the place of another. A page that lies under the closed one is not opened twice.
 * @param from The owner to close.
 * @param to The owner to stand on.
 * @return MOTECH_OK or the first failing status.
 */
static int go(int from, int to) {
    const int closed = UI_ScreenClose(from);
    if (closed != MOTECH_OK || UI_ScreenTop(UI_LAYER_MENU) == to) {
        return closed;
    }
    return UI_ScreenOpen(to);
}

/**
 * Tells whether an action leaves a page: the back button or a press on BACK.
 * @param action The solved action.
 * @return True when it does.
 */
static bool goes_back(const MwuiAction *action) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE && action->id == HEADCOUNT_ID_BACK;
    return pressed || action->kind == MWUI_ACT_BACK;
}

/**
 * Opens Screen 1 for a mode, on the count its last match had.
 * @param mode The mode.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowOpen(PlayerFlowMode mode) {
    const int chosen = choose_for(mode);
    return chosen != MOTECH_OK ? chosen : UI_ScreenOpen(HEADCOUNT_SCREEN_TOTAL);
}

/**
 * Opens Screen 2 again for the play mode of the game settings.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowSplit(void) {
    const int chosen = choose_for(mode_in_force());
    return chosen != MOTECH_OK ? chosen : UI_ScreenOpen(HEADCOUNT_SCREEN_SPLIT);
}

/**
 * Opens Player Select, Screen 3, for the play mode of the game settings.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowProfiles(void) {
    const bool match = mode_in_force() == PLAYER_FLOW_MATCH;
    const Headcount count = match ? Match_StateGet()->count : UI_SelectStateGet()->trial.count;
    return G_MenuOpenPlayerSelect(count.humans, match ? 0 : s_slot);
}

/**
 * Opens the page before Player Select again: the map page of Create Match, or Screen 2 of a Trial.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeProfiles(void) {
    return mode_in_force() == PLAYER_FLOW_MATCH ? UI_ScreenOpen(MATCH_SCREEN_SCENARIO) : G_PlayerFlowSplit();
}

/**
 * Leads Create Match on from its map page: to Player Select, or for bots alone, who have no profile, to character select.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowFighters(void) {
    return Match_StateGet()->count.humans > 0 ? G_PlayerFlowProfiles() : G_MenuOpenCharacterSelect();
}

/**
 * Handles an action of Screen 1. A number leads to Screen 2 with as many humans as before, and back leads to the page that asked.
 * @param action The solved action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int act_total(const MwuiAction *action) {
    HeadcountChoice *choice = Headcount_Choice();
    if (goes_back(action)) {
        return go(HEADCOUNT_SCREEN_TOTAL, s_mode == PLAYER_FLOW_TRIAL ? (int)TRIALS_OWNER_SUBMENU : (int)MATCH_SCREEN_MULTIPLAYER);
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        /* A long list turns with the cursor. */
        const bool turns = choice->limits.max_total - choice->limits.min_total >= HEADCOUNT_ROWS_SHOWN;
        return turns ? UI_ScreenRefresh(HEADCOUNT_SCREEN_TOTAL) : MOTECH_OK;
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    const int total = Headcount_Chosen(&choice->limits, action);
    if (total < 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    choice->count = Headcount_Split(&choice->limits, total, choice->count.humans);
    return go(HEADCOUNT_SCREEN_TOTAL, HEADCOUNT_SCREEN_SPLIT);
}

/**
 * Leaves Screen 2 for the page that follows. Screen 2 opens again when that one refuses.
 * @param open Opens the page.
 * @return MOTECH_OK or the first failing status.
 */
static int leave_split(int (*open)(void)) {
    const int closed = UI_ScreenClose(HEADCOUNT_SCREEN_SPLIT);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = open();
    if (opened == MOTECH_OK) {
        return MOTECH_OK;
    }
    const int restored = UI_ScreenOpen(HEADCOUNT_SCREEN_SPLIT);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Starts a Quickmatch with the humans and bots chosen, over the page Quickmatch was chosen on.
 * @return MOTECH_OK.
 */
static int start_quickmatch(void) {
    const Headcount count = Headcount_Choice()->count;
    Match_StateGet()->count = count;
    Frontend_StartQuickmatchPlayers(count.humans, count.bots);
    return MOTECH_OK;
}

/**
 * Leads Create Match on to its map page.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int begin_match(void) {
    return PlayerCount_Begin(Headcount_Choice()->count);
}

/**
 * Takes a press on CONTINUE.
 * @param seat The seat of the player who pressed.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int go_on(int seat) {
    if (s_mode == PLAYER_FLOW_QUICKMATCH) {
        return leave_split(start_quickmatch);
    }
    if (s_mode == PLAYER_FLOW_MATCH) {
        return leave_split(begin_match);
    }
    bool ready = false;
    const int prepared = G_TrialsPrepare(Headcount_Choice()->count, &ready);
    if (prepared != MOTECH_OK || !ready) {
        return prepared;
    }
    s_slot = seat;
    return leave_split(G_PlayerFlowProfiles);
}

/**
 * Handles an action of Screen 2: HUMANS and BOTS turn, CONTINUE leads on and back leads to Screen 1.
 * @param action The solved action.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int act_split(const MwuiAction *action) {
    HeadcountChoice *choice = Headcount_Choice();
    if (goes_back(action)) {
        return go(HEADCOUNT_SCREEN_SPLIT, HEADCOUNT_SCREEN_TOTAL);
    }
    if (Headcount_Act(&choice->limits, &choice->count, action)) {
        return UI_ScreenRefresh(HEADCOUNT_SCREEN_SPLIT);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id != HEADCOUNT_ID_CONTINUE) {
        return MOTECH_ERR_NOT_FOUND;
    }
    return Headcount_Seated(choice->count) ? go_on(action->seat) : MOTECH_OK; /* the row is dim */
}

/**
 * Handles the actions of Screen 1 and Screen 2.
 * @param owner HEADCOUNT_SCREEN_TOTAL or HEADCOUNT_SCREEN_SPLIT.
 * @param action The solved action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for another owner or a row neither page has.
 */
int G_MenuPlayerFlowAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case HEADCOUNT_SCREEN_TOTAL:
        return act_total(action);
    case HEADCOUNT_SCREEN_SPLIT:
        return act_split(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}
