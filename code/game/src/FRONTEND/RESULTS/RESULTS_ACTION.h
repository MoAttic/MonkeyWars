/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Results slice game side helpers: the record a finished match leaves in the profiles and the per
 * frame step of the sweep that opens a results screen.
 */
#ifndef FRONTEND_RESULTS_ACTION_H
#define FRONTEND_RESULTS_ACTION_H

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
