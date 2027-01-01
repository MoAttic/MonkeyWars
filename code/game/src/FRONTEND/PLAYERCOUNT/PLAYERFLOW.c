/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Leads through the two screens that choose the players of Quickmatch, Create Match and the Trials. See PLAYER_FLOW.H.
 */
#include "PORT/PLAYER_FLOW.H"

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "trials/trials_campaign.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern void Frontend_StartQuickmatchPlayers(int humans, int bots);

/** The play mode of a match. Every other one that chooses players is a Trial. */
static constexpr int FLOW_PLAY_MODE_MATCH = 0;

/** What an action on the screen that asks who plays wants. */
typedef enum Wish {
    WISH_NOTHING = 0, /* the cursor moved */
    WISH_TURN,        /* one human or one bot more or less */
    WISH_ON,          /* CONTINUE or ENTER MATCH */
    WISH_BACK,        /* the back button or GO BACK */
    WISH_UNKNOWN      /* a press on a row the screen does not have */
} Wish;

/** What the players are chosen for. */
static PlayerFlowMode s_mode = PLAYER_FLOW_MATCH;

/**
 * Finds the mode of the play mode in force. Quickmatch has no page after the count, so nothing leads back to it.
 * @return PLAYER_FLOW_MATCH or PLAYER_FLOW_TRIAL.
 */
static PlayerFlowMode mode_in_force(void) {
    return g_gameSettings.controllerMode == FLOW_PLAY_MODE_MATCH ? PLAYER_FLOW_MATCH : PLAYER_FLOW_TRIAL;
}

/**
 * Hands the screen the limits of a mode and the count its last match had.
 * @param mode The mode.
 * @return MOTECH_OK or the refusal of the list of the Trials.
 */
static int choose_for(PlayerFlowMode mode) {
    HeadcountChoice *choice = Headcount_Choice();
    s_mode = mode;
    if (mode == PLAYER_FLOW_TRIAL) {
        return G_TrialsSeats(choice);
    }
    choice->limits = Headcount_MatchLimits(G_OptionInt(HEADCOUNT_MOST_CVAR));
    choice->count = Headcount_Keep(&choice->limits, Match_StateGet()->count);
    choice->enters = mode == PLAYER_FLOW_QUICKMATCH;
    return MOTECH_OK;
}

/**
 * Opens the screen that asks who plays for a mode, on one human and the bots the mode starts on.
 * @param mode The mode.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowOpen(PlayerFlowMode mode) {
    const int chosen = choose_for(mode);
    if (chosen != MOTECH_OK) {
        return chosen;
    }
    Headcount_Start(Headcount_Choice());
    return UI_ScreenOpen(HEADCOUNT_SCREEN);
}

/**
 * Opens that screen for the play mode of the game settings with the count chosen last on it.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowReturn(void) {
    const int chosen = choose_for(mode_in_force());
    if (chosen != MOTECH_OK) {
        return chosen;
    }
    return UI_ScreenOpen(HEADCOUNT_SCREEN);
}

/**
 * Opens Player Select for the play mode of the game settings.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowProfiles(void) {
    const bool match = mode_in_force() == PLAYER_FLOW_MATCH;
    const Headcount count = match ? Match_StateGet()->count : UI_SelectStateGet()->trial.count;
    return G_MenuOpenPlayerSelect(count.humans);
}

/**
 * Opens the page before the mode page of Create Match again: Player Select, or for bots alone, who have no profile, the humans and bots.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeMaps(void) {
    return Match_StateGet()->count.humans > 0 ? G_PlayerFlowProfiles() : G_PlayerFlowReturn();
}

/**
 * Opens the page before character select again: the map page of Create Match, the list of the Trials for Time Trial, or Player
 * Select of another Trial.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeFighters(void) {
    if (g_gameSettings.controllerMode == TRIALS_PLAY_TIME) {
        return UI_ScreenOpen(TRIALS_OWNER_SUBMENU);
    }
    return mode_in_force() == PLAYER_FLOW_MATCH ? UI_ScreenOpen(MATCH_SCREEN_MAPS) : G_PlayerFlowProfiles();
}

/**
 * Puts the page that follows the count in place of the screen, which opens again when that page refuses.
 * @param open Opens the page.
 * @return MOTECH_OK or the first failing status.
 */
static int follow_with(int (*open)(void)) {
    const int closed = UI_ScreenClose(HEADCOUNT_SCREEN);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = open();
    if (opened == MOTECH_OK) {
        return MOTECH_OK;
    }
    const int restored = UI_ScreenOpen(HEADCOUNT_SCREEN);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Enters a Quickmatch with the humans and bots chosen. The screen stands under the sweep to black, and the match start closes it.
 * @return MOTECH_OK.
 */
static int enter_quickmatch(void) {
    const Headcount count = Headcount_Choice()->count;
    Match_StateGet()->count = count;
    Frontend_StartQuickmatchPlayers(count.humans, count.bots);
    return MOTECH_OK;
}

/**
 * Leads Create Match on to Player Select, or for bots alone, who have no profile, to its mode page.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int begin_match(void) {
    const Headcount count = Headcount_Choice()->count;
    const int begun = PlayerCount_Begin(count);
    if (begun != MOTECH_OK) {
        return begun;
    }
    return count.humans > 0 ? G_PlayerFlowProfiles() : UI_ScreenOpen(MATCH_SCREEN_MODE);
}

/**
 * Leads Create Match or a Trial on from the players that were chosen.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int begin(void) {
    if (s_mode == PLAYER_FLOW_MATCH) {
        return follow_with(begin_match);
    }
    bool ready = false;
    const int prepared = G_TrialsPrepare(Headcount_Choice()->count, &ready);
    if (prepared != MOTECH_OK || !ready) {
        return prepared;
    }
    return follow_with(G_PlayerFlowProfiles);
}

/**
 * Leads on with the humans and bots chosen: into the match for Quickmatch, and to the page that follows for any other mode.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int lead_on(void) {
    return s_mode == PLAYER_FLOW_QUICKMATCH ? enter_quickmatch() : begin();
}

/**
 * Leaves the screen for the page that asked. A page that lies under the closed screen is not opened twice.
 * @return MOTECH_OK or the first failing status.
 */
static int leave(void) {
    const int asked = s_mode == PLAYER_FLOW_TRIAL ? (int)TRIALS_OWNER_SUBMENU : (int)MATCH_SCREEN_MULTIPLAYER;
    const int closed = UI_ScreenClose(HEADCOUNT_SCREEN);
    if (closed != MOTECH_OK || UI_ScreenTop(UI_LAYER_MENU) == asked) {
        return closed;
    }
    return UI_ScreenOpen(asked);
}

/**
 * Reads what an action wants of the screen. A turn is applied by this.
 * @param choice The choice.
 * @param action The solved action.
 * @return The wish.
 */
static Wish wish_of(HeadcountChoice *choice, const MwuiAction *action) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    const bool pressed_back = pressed && action->id == HEADCOUNT_ID_BACK;
    if (action->kind == MWUI_ACT_BACK || pressed_back) {
        return WISH_BACK;
    }
    if (Headcount_Act(choice, action)) {
        return WISH_TURN;
    }
    if (!pressed) {
        return WISH_NOTHING;
    }
    return action->id == Headcount_WayOn(choice) ? WISH_ON : WISH_UNKNOWN;
}

/**
 * Handles the actions of the screen that asks who plays.
 * @param owner HEADCOUNT_SCREEN.
 * @param action The solved action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for another owner or a row the screen does not have.
 */
int G_MenuPlayerFlowAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    if (owner != HEADCOUNT_SCREEN) {
        return MOTECH_ERR_NOT_FOUND;
    }
    switch (wish_of(Headcount_Choice(), action)) {
    case WISH_TURN:
        return UI_ScreenRefresh(HEADCOUNT_SCREEN);
    case WISH_ON:
        return lead_on();
    case WISH_BACK:
        return leave();
    case WISH_UNKNOWN:
        return MOTECH_ERR_NOT_FOUND;
    case WISH_NOTHING: /* the cursor moved */
        break;
    }
    return MOTECH_OK;
}
