/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a menu pane. See mwui_flicker.h. */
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
 * Starts a burst with its first dip on this tick.
 * @param flicker The pane.
 * @param dips The dips of the burst, 1 to MWUI_FLICKER_DIPS.
 */
static void start(MwuiFlicker *flicker, int dips) {
    flicker->count = dips;
    flicker->at = 0;
    for (int i = 0; i < dips; i++) {
        const int drop = MWUI_FLICKER_DROP_LEAST + roll(flicker, MWUI_FLICKER_DROP_MOST - MWUI_FLICKER_DROP_LEAST + 1);
        flicker->spacing[i] = 1 + roll(flicker, MWUI_FLICKER_SPACING_MOST);
        flicker->depths[i] = (float)drop / (float)MWUI_FLICKER_DROP_MOST;
    }
    flicker->depth = flicker->depths[0];
}

void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed) {
    *flicker = (MwuiFlicker){.seed = seed ? seed : 1u};
}

void mwui_flicker_land(MwuiFlicker *flicker) {
    start(flicker, MWUI_FLICKER_LAND_DIPS);
}

bool mwui_flicker_runs(const MwuiFlicker *flicker) {
    return flicker->count > 0;
}

bool mwui_flicker_step(MwuiFlicker *flicker) {
    flicker->depth = 0.0f;
    if (flicker->count == 0) {
        flicker->wait -= flicker->wait > 0;
        if (flicker->wait > 0 || roll(flicker, 100) >= MWUI_FLICKER_CHANCE) {
            return false;
        }
        start(flicker, 1 + roll(flicker, MWUI_FLICKER_DIPS));
        return true;
    }
    /* The last dip ends the burst on the tick after it, whatever its spacing. */
    if (flicker->at + 1 >= flicker->count) {
        flicker->count = 0;
        flicker->wait = MWUI_FLICKER_REST_TICKS;
        return false;
    }
    if (--flicker->spacing[flicker->at] > 0) {
        return false;
    }
    flicker->depth = flicker->depths[++flicker->at];
    return true;
}
