/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How often a bot may put a loaded weapon away. */
#ifndef AI_NAV_SWAPRATE_H
#define AI_NAV_SWAPRATE_H
#include <stdbool.h>

/**
 * Tells whether bots swap a loaded weapon as often as on the console, which g_botRapidSwap asks for. Without it a bot that
 * swapped keeps the new weapon for a while.
 *
 * @return True for the rate of the console.
 */
bool Nav_SwapsRapidly(void);
#endif
