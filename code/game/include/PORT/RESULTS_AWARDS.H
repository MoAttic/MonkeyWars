/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the results screens take from the awards of the port. The match results and the trial results show the badge of a
 * new award in the column of the new medals, under them, and no more than the column holds.
 */
#ifndef PORT_RESULTS_AWARDS_H
#define PORT_RESULTS_AWARDS_H

#include "ui/screens/honors_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Sets the new awards of a player for the results that open next.
 * @param player The player, 0 to 3. Another one changes nothing.
 * @param count How many awards, 0 for none.
 * @param keys The image keys of their flat badges, which are copied.
 */
void G_ResultsSetAwards(int player, int count, char keys[][HONORS_KEY_BYTES]);

/**
 * Finds who won the finished match, by the order of the results table.
 * @return The settings slot of the winner when a local human won, else -1.
 */
int G_ResultsWinner(void);

#ifdef __cplusplus
}
#endif

#endif
