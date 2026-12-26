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
 * Starts the next dip of the burst, slow when it is its turn.
 * @param flicker The pane.
 */
static void start_dip(MwuiFlicker *flicker) {
    const bool slow = flicker->dips == flicker->slow;
    const int least = slow ? MWUI_FLICKER_SLOW_DEPTH_LEAST : MWUI_FLICKER_SHARP_DEPTH_LEAST;
    flicker->length = slow ? MWUI_FLICKER_SLOW_LEAST + roll(flicker, MWUI_FLICKER_SLOW_SPAN)
                           : MWUI_FLICKER_SHARP_LEAST + roll(flicker, 2);
    flicker->peak = (float)(least + roll(flicker, 101 - least)) / 100.0f;
    flicker->at = 0;
}

/**
 * Moves the dip that runs by one tick: up to its depth in the first third, then down to nothing past its last tick.
 * @param flicker The pane.
 */
static void run_dip(MwuiFlicker *flicker) {
    const int top = (flicker->length + 2) / 3;
    const int at = ++flicker->at;
    flicker->depth = flicker->peak * (at <= top ? (float)at / (float)top
                                                : (float)(flicker->length + 1 - at) / (float)(flicker->length + 1 - top));
    if (at < flicker->length) {
        return;
    }
    flicker->length = 0;
    if (--flicker->dips > 0) {
        flicker->gap = roll(flicker, MWUI_FLICKER_GAP_SPAN);
    } else {
        flicker->wait = MWUI_FLICKER_WAIT_TICKS;
    }
}

void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed) {
    *flicker = (MwuiFlicker){.seed = seed ? seed : 1u, .wait = MWUI_FLICKER_WAIT_TICKS};
}

bool mwui_flicker_step(MwuiFlicker *flicker) {
    if (flicker->length > 0) {
        run_dip(flicker);
        return false;
    }
    flicker->depth = 0.0f;
    if (flicker->dips > 0) {
        if (flicker->gap > 0) {
            --flicker->gap;
            return false;
        }
    } else {
        if (flicker->wait > 0) {
            --flicker->wait;
            return false;
        }
        if (roll(flicker, 100) >= MWUI_FLICKER_CHANCE) {
            return false;
        }
        flicker->dips = 1 + roll(flicker, MWUI_FLICKER_DIPS);
        flicker->slow = roll(flicker, flicker->dips + 1);
    }
    start_dip(flicker);
    run_dip(flicker);
    return true;
}
