/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The three screens that choose the players of a match, one way for Quickmatch, Create Match and the Trials: how many players
 * (ui/screens/headcount.h), players and bots, and Player Select, which Quickmatch leaves out. Each page takes the place of the one
 * before and back opens that one again.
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
 * Opens Screen 1 for a mode, on the count its last match had.
 * @param mode The mode.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowOpen(PlayerFlowMode mode);

/**
 * Opens Screen 2 again for the play mode of the game settings, from Player Select or from the arena page of a match of bots alone.
 * The page it is opened from has closed.
 * @return MOTECH_OK or the refusal of the count or the page.
 */
int G_PlayerFlowSplit(void);

/**
 * Opens Player Select, Screen 3, again for the play mode of the game settings, from the page it led to, which has closed.
 * @return MOTECH_OK or the refusal of the page.
 */
int G_PlayerFlowProfiles(void);

/**
 * Handles the actions of Screen 1 and Screen 2.
 * @param owner HEADCOUNT_SCREEN_TOTAL or HEADCOUNT_SCREEN_SPLIT.
 * @param action The solved action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or MOTECH_ERR_NOT_FOUND for another owner or a row neither page has.
 */
int G_MenuPlayerFlowAction(int owner, const MwuiAction *action);

/**
 * Reads who may play the Trial chosen from the list and who did last.
 * @param choice Receives the limits and the count, one player when nobody chose yet.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing destination or MOTECH_ERR_NOMEM for a list that does not read.
 * @behavior Implemented in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c, as the one below.
 */
int G_TrialsSeats(HeadcountChoice *choice);

/**
 * Sets the game to the Trial chosen from the list. A Trial that cannot start says why in a notice over the page.
 * @param count Who plays.
 * @param ready Receives whether it can start.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM for a list that does not read, or the refusal of the notice.
 */
int G_TrialsPrepare(Headcount count, bool *ready);

#ifdef __cplusplus
}
#endif

#endif
