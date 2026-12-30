/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "AI/NAV/SWAPRATE.H"

#include "PORT/GAME_OPTIONS.H"

bool Nav_SwapsRapidly(void) {
    return G_OptionToggle("g_botRapidSwap");
}
