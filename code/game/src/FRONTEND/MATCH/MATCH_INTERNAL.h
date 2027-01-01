/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side seams between the match setup screen actions and their state operations.
 */
#ifndef FRONTEND_MATCH_INTERNAL_H
#define FRONTEND_MATCH_INTERNAL_H

#include "ui/mwui_input.h"
#include "ui/screens/match_ids.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Puts the game settings in the custom game mode and deals the bots, for the pages that follow the count.
 * @param count The humans and bots of the match.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a count no match has or more humans than character select seats.
 */
int PlayerCount_Begin(Headcount count);

/**
 * Deals the bots the match options open with, at the skill of the bots dealt before. A deal of as many bots stays.
 * @param bots How many.
 */
void MatchOptions_DealBots(int bots);

/**
 * Applies the chosen mode and entry to the match that starts next. RANDOM and GAUNTLET start a rotation at its first arena, any
 * other entry selects its own arena and ends the rotation.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when no page prepared a choice or the mode has no such arena.
 */
int Setup_Confirm(void);

/** Forgets the choice, so the next visit starts on Blood Lust and its first arena. */
void Setup_Release(void);

/**
 * Takes the choice up again after a match, for the map page that follows its results.
 * @param type The match type that was played.
 * @param level The level it was played on, where the cursor of the page stands. A mode without it has the question mark.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a type no mode of the mode page has or a level with no name.
 */
int Setup_Return(int type, int level);

/**
 * Turns the mode to the next one, around both ends. The arena stays where the next mode plays on it too.
 * @param delta Below zero turns back, any other value turns forward.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a level with no name, or the refusal of the refresh of the mode page.
 */
int Setup_TurnMode(int delta);

/**
 * Turns the mode between free for all and teams. A mode that plays one of them alone stays as it is.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a level with no name, or the refusal of the refresh of the mode page.
 */
int Setup_TurnSides(void);

/**
 * Sets the match to the entry a row of the map page stands for.
 * @param row MATCH_ROW_ENTRY + the entry.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row that is no entry of the mode or a level with no name, or the refusal of the
 *         refresh of the map page.
 */
int Setup_Choose(int row);

/**
 * Reads the rules of the mode into the shared state and opens the match options screen. The bots stay as character select left them.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int MatchOptions_Open(void);

/**
 * Changes a setting of the match options screen by one and refreshes it. Every number wraps at its ends.
 * @param row MATCH_ROW_LIMIT + a MatchLimit or MATCH_ROW_KILL_FRIEND.
 * @param delta Below zero turns back, any other value turns forward.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for another row, MOTECH_ERR_INVALID for a row the match type does not use, or the
 *         refusal of the cue or the refresh.
 */
int MatchOptions_Step(int row, int delta);

/** Frees the seats the bots of an earlier match hold and seats the bots of this one. */
void MatchOptions_SeatBots(void);

#ifdef __cplusplus
}
#endif

#endif
