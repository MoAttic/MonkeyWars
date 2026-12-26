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

/** Audio cues of the match setup screens, numbered as data/audio/cues.json names them. */
enum {
    MATCH_CUE_COUNT_STEP = 3713,
    MATCH_CUE_OPTION_STEP = 3712,
    MATCH_CUE_REFUSE = 3708,
    MATCH_CUE_SCENARIO_OPEN = 3704
};

/**
 * Plays one cue of the match setup screens as a flat event.
 * @param cue Cue identifier.
 * @return MOTECH_OK or the S_EventPlay error.
 */
int Match_CuePlay(unsigned cue);

/**
 * Steps the player count of screen 26 and refreshes the screen.
 * @param delta Plus or minus one, or zero to advance and wrap as an accept does.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int PlayerCount_Step(int delta);

/**
 * Puts the game settings in the custom game mode for a number of local players and opens character select.
 * @param players Number of local players from 1 to 4.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int PlayerCount_OpenCharacterSelect(int players);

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
 * Reads the rules and the bots into the shared state, deals the bots a match with one local player must have and opens the
 * match options screen.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int MatchOptions_Open(void);

/**
 * Changes a setting of the match options screen by one and refreshes it. Every number wraps at its ends.
 * @param row MATCH_ROW_MODE, MATCH_ROW_LIMIT + a MatchLimit, MATCH_ROW_TEAMS, MATCH_ROW_KILL_FRIEND, MATCH_ROW_BOTS or
 *        MATCH_ROW_BOT_SKILL.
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
