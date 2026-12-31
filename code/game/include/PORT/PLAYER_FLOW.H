/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The screens that choose the players of a match, one way for Quickmatch, Create Match and the Trials: the one that asks
 * for the humans and the bots (ui/screens/headcount.h), and Player Select right after it, which Quickmatch and a match of bots alone
 * leave out. The map page of Create Match follows, so character select knows whether the match plays in teams. Each page takes the
 * place of the one before and back opens that one again. Quickmatch enters its match from the first screen.
 */
#ifndef PORT_PLAYER_FLOW_H
#define PORT_PLAYER_FLOW_H

#include <stdbool.h>

#include "ui/mwui_input.h"
#include "ui/screens/headcount.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What the players are chosen for. */
typedef enum PlayerFlowMode { PLAYER_FLOW_QUICKMATCH, PLAYER_FLOW_MATCH, PLAYER_FLOW_TRIAL } PlayerFlowMode;

/**
 * Opens the screen that asks who plays for a mode, on one human and the bots the mode starts on.
 * @param mode The mode.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowOpen(PlayerFlowMode mode);

/**
 * Opens that screen for the play mode of the game settings with the count chosen last on it. The page it led to leads back this way
 * once it has closed.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowReturn(void);

/**
 * Opens Player Select again for the play mode of the game settings, from the page it led to, which has closed.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowProfiles(void);

/**
 * Opens the page before the map page of Create Match again: Player Select, or for bots alone, who have no profile, the humans and bots.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeMaps(void);

/**
 * Opens the page before character select again: the map page of Create Match, or Player Select of a Trial.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowBeforeFighters(void);

/**
 * Handles the actions of the screen that asks who plays.
 * @param owner HEADCOUNT_SCREEN.
 * @param action The solved action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for another owner or a row the screen does not have.
 */
int G_MenuPlayerFlowAction(int owner, const MwuiAction *action);

/**
 * Takes a Trial and leaves the list for the screen that asks who plays it.
 * @param place The place of the Trial in the list, from 0.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a place past the end of the list or a list that is not open, or the refusal of the screen.
 * @behavior Also takes a Trial whose row is disabled, which the list itself refuses. Implemented in
 *           code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c, as the two below.
 */
int G_TrialsChoose(int place);

/**
 * Reads who may play the Trial chosen from the list and who did last.
 * @param choice Receives the limits and the count, one player when nobody chose yet.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 */
int G_TrialsSeats(HeadcountChoice *choice);

/**
 * Sets the game to the Trial chosen from the list. A Trial that cannot start says why in a notice over the page.
 * @param count Who plays.
 * @param ready Receives whether it can start.
 * @return MOTECH_OK or the refusal of the notice.
 */
int G_TrialsPrepare(Headcount count, bool *ready);

#ifdef __cplusplus
}
#endif

#endif
