/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Results slice game side helpers: the record a finished match leaves in the profiles and the per
 * frame step of the sweep that opens a results screen.
 */
#ifndef FRONTEND_RESULTS_ACTION_H
#define FRONTEND_RESULTS_ACTION_H

#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "modes/modes.h"

/** Gives the reason of a match that ended at its goal, which the results rank by. A mode of the menus ranks by points. */
static inline int G_ResultsGoalReason(void) {
    static const int reasons[] = {[MODES_GOAL_OWN] = MATCH_END_SCORE_LIMIT,
                                  [MODES_GOAL_FRAGS] = MATCH_END_SCORE_LIMIT,
                                  [MODES_GOAL_TAGS] = MATCH_END_TAG_LIMIT,
                                  [MODES_GOAL_FLAGS] = MATCH_END_POINT_TARGET};
    return reasons[Modes_GoalOf(g_currentResultMode.kind)];
}

/**
 * Records the finished match in the profiles of its humans: kills and deaths, and outside a trial the win of the first row of
 * the table and the medals, which the table then shows. The caller runs it once for each match, before screen 17 opens and
 * before a card is saved.
 */
void G_ResultsRecordMatch(void);

/**
 * Steps the results sweep by a step of time, and opens the waiting screen once it ends.
 */
void G_ResultsFrameTick(double seconds);

#endif
