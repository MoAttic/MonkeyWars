/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Arena category and entry state of the scenario and arena setup screen (screen 20).
 */
#include "../MATCH/MATCH_INTERNAL.h"
#include "motech/status.h"
#include "ui/ui_screen.h"

extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);

/**
 * Reads the entry count of the category the state names.
 * @param match Shared setup state.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a category with no arenas.
 */
static int setup_load_entries(MatchState *match) {
    match->category_count = MATCH_ARENA_CATEGORIES;
    match->selection_count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(match->category));
    if (match->selection_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_OK;
}

/**
 * Reads the arena catalogue sizes into the shared state and plays the open cue once per visit.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Prepare(void) {
    MatchState *match = Match_StateGet();

    if (match->category_count != 0) {
        return MOTECH_OK;
    }
    match->category = 0;
    match->selection = 0;
    int status = setup_load_entries(match);
    if (status != MOTECH_OK) {
        return status;
    }
    (void)Match_CuePlay(MATCH_CUE_SCENARIO_OPEN);
    return MOTECH_OK;
}

/** Forgets the arena catalogue sizes so the next visit prepares them again. */
void Setup_Release(void) {
    MatchState *match = Match_StateGet();

    match->category_count = 0;
    match->selection_count = 0;
}

/**
 * Steps the arena category or entry of the scenario screen and refreshes it.
 * @param row MATCH_ROW_CATEGORY or MATCH_ROW_ARENA.
 * @param delta Plus or minus one.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Step(int row, int delta) {
    MatchState *match = Match_StateGet();

    if (row == MATCH_ROW_CATEGORY) {
        match->category = (match->category + delta + MATCH_ARENA_CATEGORIES) % MATCH_ARENA_CATEGORIES;
        match->selection = 0;
        int status = setup_load_entries(match);
        if (status != MOTECH_OK) {
            return status;
        }
    } else if (row == MATCH_ROW_ARENA) {
        match->selection = (match->selection + delta + match->selection_count) % match->selection_count;
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    int status = Match_CuePlay(MATCH_CUE_ARENA_STEP);
    if (status != MOTECH_OK) {
        return status;
    }
    return UI_ScreenRefresh(MATCH_SCREEN_SCENARIO);
}
