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
 * Puts the game settings in the custom game mode, deals the bots and opens Player Select, or character select for bots alone.
 * @param count The humans and bots of the match.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a count no match has or more humans than character select seats, or the refusal of
 *         the page.
 */
int PlayerCount_Begin(Headcount count);

/**
 * Deals the bots the match options open with, at the skill of the bots dealt before. A deal of as many bots stays.
 * @param bots How many.
 */
void MatchOptions_DealBots(int bots);

/**
 * Applies the chosen category and arena to the match that starts next. Entry 0 of a category starts a cup of random
 * stages and draws its first one, any other entry selects its own arena and no cup.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the scenario screen prepared no choice or the cup has no stage.
 */
int Setup_Confirm(void);

/** Forgets the arena catalogue sizes so the next visit prepares them again. */
void Setup_Release(void);

/**
 * Sets the match to the entry a row of the scenario screen stands for, names it and refreshes the screen.
 * @param row MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE + entry.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row that is no entry or a level with no name, or the refusal of the refresh.
 */
int Setup_Choose(int row);

/**
 * Turns the mode of the scenario screen to the next one, around both ends: the four heads, every mode that needs nothing but places
 * to start from, and the pack arenas while there are any. Its maps follow it.
 * @param delta Below zero turns back, any other value turns forward.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_TurnMode(int delta);

/**
 * Sets the scenario screen to the mode of a head.
 * @param row MATCH_ROW_HEAD + a category, or + MATCH_CATEGORY_PACK.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row that is no head on show, or the refusal of the refresh.
 */
int Setup_ChooseHead(int row);

/**
 * Sets the match to a mode of the mode page and refreshes the page.
 * @param row MATCH_ROW_KIND + the place of the mode.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row that is no mode of the arena, or the refusal of the refresh.
 */
int Setup_ChooseKind(int row);

/**
 * Reads the rules of the mode into the shared state and opens the match options screen. The bots stay as character select left them.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int MatchOptions_Open(void);

/**
 * Changes a setting of the match options screen by one and refreshes it. Every number wraps at its ends.
 * @param row MATCH_ROW_LIMIT + a MatchLimit, MATCH_ROW_TEAMS or MATCH_ROW_KILL_FRIEND.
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
