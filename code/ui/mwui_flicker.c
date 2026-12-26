/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a standing menu pane. See mwui_flicker.h. */
#include "mwui_flicker.h"

/**
 * Draws the next number of the pane's stream (xorshift), so a menu never takes a number from the match.
 * @param flicker The pane.
 * @param limit One past the largest number wanted, above zero.
 * @return A number from 0 to limit less one.
 */
static int roll(MwuiFlicker *flicker, int limit) {
    uint32_t x = flicker->seed;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    flicker->seed = x;
    return (int)(x % (uint32_t)limit);
}

/**
 * Draws the next gap.
 * @param flicker The pane.
 * @return Ticks from one start to the next.
 */
static int next_gap(MwuiFlicker *flicker) {
    return MWUI_FLICKER_GAP_LEAST + roll(flicker, MWUI_FLICKER_GAP_MOST - MWUI_FLICKER_GAP_LEAST + 1);
}

void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed) {
    *flicker = (MwuiFlicker){.seed = seed ? seed : 1u};
    flicker->wait = next_gap(flicker);
}

bool mwui_flicker_step(MwuiFlicker *flicker) {
    const bool starts = flicker->at == 0 && flicker->wait == 0;
    if (starts) {
        flicker->gap = next_gap(flicker);
    } else if (flicker->at == 0) {
        --flicker->wait;
        return false;
    }
    const int at = ++flicker->at;
    const int past = at <= MWUI_FLICKER_RISE_TICKS ? at : 2 * MWUI_FLICKER_RISE_TICKS - at;
    flicker->depth = (float)past / (float)MWUI_FLICKER_RISE_TICKS;
    if (at == 2 * MWUI_FLICKER_RISE_TICKS) {
        flicker->at = 0;
        flicker->wait = flicker->gap - at;
    }
    return starts;
}
