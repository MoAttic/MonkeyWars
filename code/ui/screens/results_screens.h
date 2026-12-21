/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Row ids and the next game countdown of the match results and results model preview screens.
 */
#ifndef RESULTS_SCREENS_H
#define RESULTS_SCREENS_H

#ifdef __cplusplus
extern "C" {
#endif

/** Screens.h owner id of the post match results screen. */
#define RESULTS_OWNER_RESULTS 17
/** Screens.h owner id of the results model preview screen. */
#define RESULTS_OWNER_PREVIEW 18

/** Focusable row and viewport ids of the results screens, the ids G_MenuResultsAction receives. */
enum {
    RESULTS_ROW_NEXT = 1701,
    RESULTS_ROW_PAK = 1702,
    RESULTS_ROW_EXIT = 1703,
    RESULTS_VIEW_MODEL = 1704,
    RESULTS_PREVIEW_ROW_CONTINUE = 1801,
    RESULTS_PREVIEW_ROW_BACK = 1802,
    RESULTS_PREVIEW_VIEW_MODEL = 1803
};

/**
 * Sets the whole seconds left before the next game starts.
 * @param seconds Seconds left, or a negative value when no next game is queued.
 * @behavior The countdown label of both screens reads this value on the next refresh.
 */
void UI_ResultsCountdownSet(int seconds);

/**
 * Reads the whole seconds left before the next game starts.
 * @return Seconds left, or a negative value when no next game is queued.
 */
int UI_ResultsCountdownGet(void);

#ifdef __cplusplus
}
#endif

#endif
