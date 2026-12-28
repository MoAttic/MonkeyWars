/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The results page of a dedicated server, where nobody presses a key.
 */
#ifndef SV_RESULTS_H
#define SV_RESULTS_H

#include <stdbool.h>

/**
 * Leaves the results of a finished match for the main menu, where the next match starts.
 * @return True when the results stood open.
 */
bool Sv_ResultsLeave(void);

#endif
