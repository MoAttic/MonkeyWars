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
    MATCH_CUE_ARENA_STEP = 3709,
    MATCH_CUE_SCENARIO_OPEN = 3704
};

/** Arena categories the scenario screen pages through. */
enum { MATCH_ARENA_CATEGORIES = 4 };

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
 * Steps the arena category or entry of the scenario screen and refreshes it.
 * @param row MATCH_ROW_CATEGORY or MATCH_ROW_ARENA.
 * @param delta Plus or minus one.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Step(int row, int delta);

#ifdef __cplusplus
}
#endif

#endif
