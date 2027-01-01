/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Leads through the two screens that choose the players of Quickmatch, Create Match and the Trials. See PLAYER_FLOW.H.
 */
#include "PORT/PLAYER_FLOW.H"

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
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
    WISH_TURN,        /* one warrior more or less in the row in force */
    WISH_ON,          /* the row in force or CONTINUE is pressed */
    WISH_BACK,        /* the back button or GO BACK */
    WISH_UNKNOWN      /* a press on a row the screen does not have now */
} Wish;

/** What the players are chosen for, and the controller whose pak a Trial for one player reads. */
static PlayerFlowMode s_mode = PLAYER_FLOW_MATCH;
static int s_slot;

/** How long the thud of a confirmed row stands alone before what follows it shows, and how near to its end a tick has to come. */
static constexpr double CONFIRM_SECONDS = 0.25, CONFIRM_NEAR = 1e-6;

/** What is left of that time, 0 while no row waits. */
static double s_confirming;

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
    s_confirming = 0.0;
    if (mode == PLAYER_FLOW_TRIAL) {
        return G_TrialsSeats(choice);
    }
    choice->limits = Headcount_MatchLimits(G_OptionInt(HEADCOUNT_MOST_CVAR));
    choice->count = Headcount_Keep(&choice->limits, Match_StateGet()->count);
    choice->enters = mode == PLAYER_FLOW_QUICKMATCH;
    return MOTECH_OK;
}

/**
 * Opens the screen that asks who plays for a mode, on one human.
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
 * Opens that screen for the play mode of the game settings with the count chosen last on it, on the step that chose it.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowReturn(void) {
    const int chosen = choose_for(mode_in_force());
    if (chosen != MOTECH_OK) {
        return chosen;
    }
    Headcount_Reopen(Headcount_Choice());
    return UI_ScreenOpen(HEADCOUNT_SCREEN);
}

/**
 * Opens Player Select for the play mode of the game settings.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowProfiles(void) {
    const bool match = mode_in_force() == PLAYER_FLOW_MATCH;
    const Headcount count = match ? Match_StateGet()->count : UI_SelectStateGet()->trial.count;
    return G_MenuOpenPlayerSelect(count.humans, match ? 0 : s_slot);
}

/**
 * Opens the page before the mode page of Create Match again: Player Select, or for bots alone, who have no profile, the humans and bots.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeMaps(void) {
    return Match_StateGet()->count.humans > 0 ? G_PlayerFlowProfiles() : G_PlayerFlowReturn();
}

/**
 * Opens the page before character select again: the map page of Create Match, or Player Select of a Trial.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeFighters(void) {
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
 * @param seat The seat of the player who pressed.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int begin(int seat) {
    if (s_mode == PLAYER_FLOW_MATCH) {
        return follow_with(begin_match);
    }
    bool ready = false;
    const int prepared = G_TrialsPrepare(Headcount_Choice()->count, &ready);
    if (prepared != MOTECH_OK || !ready) {
        return prepared;
    }
    s_slot = seat < COM_SEAT_LOCAL_MAX ? seat : 0; /* a pad no player holds has no slot of its own */
    return follow_with(G_PlayerFlowProfiles);
}

/**
 * Shows the next step of the screen, which lights up with the static of steel that has landed.
 * @return MOTECH_OK or the refusal of the page.
 */
static int show_step(void) {
    UI_SceneCrackle(UI_LAYER_MENU);
    return UI_ScreenRefresh(HEADCOUNT_SCREEN);
}

void G_PlayerFlowTick(double seconds) {
    if (s_confirming <= 0.0) {
        return;
    }
    if (UI_ScreenTop(UI_LAYER_MENU) != HEADCOUNT_SCREEN) {
        s_confirming = 0.0;
        return;
    }
    s_confirming -= seconds;
    if (s_confirming > CONFIRM_NEAR) {
        return;
    }
    s_confirming = 0.0;
    HeadcountChoice *choice = Headcount_Choice();
    if (choice->step != HEADCOUNT_STEP_HUMANS || !Headcount_AcceptHumans(choice)) {
        choice->step = HEADCOUNT_STEP_READY;
    }
    const int status = show_step();
    if (status != MOTECH_OK) {
        /* invariant: the count is inside its limits here, so the open page always builds */
        G_Fatal("the players of a Quickmatch could not be shown: status %d", status);
    }
}

/**
 * Takes an accept: the humans lead to the bots on the same screen, and the bots lead on. Humans that fill the match lead on at once.
 * Quickmatch locks the row in with a thud first and goes on after a short wait. Its ready count enters the match.
 * @param seat The seat of the player who pressed.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int accept(int seat) {
    HeadcountChoice *choice = Headcount_Choice();
    if (choice->step == HEADCOUNT_STEP_READY) {
        return enter_quickmatch();
    }
    if (choice->enters) {
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_CHOICE);
        s_confirming = CONFIRM_SECONDS;
        return MOTECH_OK;
    }
    if (choice->step == HEADCOUNT_STEP_HUMANS && Headcount_AcceptHumans(choice)) {
        return show_step();
    }
    return begin(seat);
}

/**
 * Undoes one step with the tick of a row: a ready count opens its last row again and the bots fold away. From the humans the page
 * that asked comes back. A page that lies under the closed screen is not opened twice. A row that was confirmed waits no more.
 * @return MOTECH_OK or the first failing status.
 */
static int undo(void) {
    HeadcountChoice *choice = Headcount_Choice();
    s_confirming = 0.0;
    if (choice->step != HEADCOUNT_STEP_HUMANS) {
        if (choice->step == HEADCOUNT_STEP_READY) {
            Headcount_Reopen(choice);
        } else {
            Headcount_FoldBots(choice);
        }
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_MOVE_SOUND);
        return UI_ScreenRefresh(HEADCOUNT_SCREEN);
    }
    const int asked = s_mode == PLAYER_FLOW_TRIAL ? (int)TRIALS_OWNER_SUBMENU : (int)MATCH_SCREEN_MULTIPLAYER;
    const int closed = UI_ScreenClose(HEADCOUNT_SCREEN);
    if (closed != MOTECH_OK || UI_ScreenTop(UI_LAYER_MENU) == asked) {
        return closed;
    }
    return UI_ScreenOpen(asked);
}

/**
 * Reads what an action wants of the screen as it stands. A turn is applied by this. While a confirmed row waits, only back is heard.
 * @param choice The choice.
 * @param action The solved action.
 * @return The wish.
 */
static Wish wish_of(HeadcountChoice *choice, const MwuiAction *action) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE;
    const bool on_back = pressed && action->id == HEADCOUNT_ID_BACK;
    if (on_back || action->kind == MWUI_ACT_BACK) {
        return WISH_BACK;
    }
    if (s_confirming > 0.0) {
        return WISH_NOTHING;
    }
    if (!pressed) {
        return Headcount_Act(choice, action) ? WISH_TURN : WISH_NOTHING;
    }
    const bool leads = action->id == HEADCOUNT_ID_CONTINUE && !choice->enters;
    return leads || action->id == Headcount_Row(choice) ? WISH_ON : WISH_UNKNOWN;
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
        return accept(action->seat);
    case WISH_BACK:
        return undo();
    case WISH_UNKNOWN:
        return MOTECH_ERR_NOT_FOUND;
    case WISH_NOTHING: /* the cursor moved, or a confirmed row waits */
        break;
    }
    return MOTECH_OK;
}
