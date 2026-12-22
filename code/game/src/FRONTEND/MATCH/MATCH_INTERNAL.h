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
 * Seats the chosen number of local players in the game settings.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int PlayerCount_Confirm(void);

/**
 * Seats players local slots, initializes the character select state, and opens screen 7.
 * @param players Number of local players from 1 to 4.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int PlayerCount_OpenCharacterSelect(int players);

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
