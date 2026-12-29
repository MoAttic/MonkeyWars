/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a menu pane. See mwui_flicker.h. */
#include "mwui_flicker.h"

#include <math.h>

/** Taken off a time that is compared: far under any step, far over the rounding of a sum of steps. */
static const double k_rounding_seconds = 1e-6;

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
 * Starts a burst.
 * @param flicker The pane.
 * @param dips The dips of the burst, 1 to MWUI_FLICKER_DIPS.
 * @param at When its first dip is at its deepest.
 */
static void start(MwuiFlicker *flicker, int dips, double at) {
    flicker->count = dips;
    flicker->heard = 0;
    flicker->waits = false;
    for (int i = 0; i < dips; i++) {
        const int drop = MWUI_FLICKER_DROP_LEAST + roll(flicker, MWUI_FLICKER_DROP_MOST - MWUI_FLICKER_DROP_LEAST + 1);
        flicker->at[i] = at;
        flicker->depths[i] = (float)drop / (float)MWUI_FLICKER_DROP_MOST;
        at += (1 + roll(flicker, MWUI_FLICKER_SPACING_MOST)) * MWUI_FLICKER_DIP_SECONDS;
    }
}

/**
 * Sets when the next burst starts. Its chance is the same at every moment, so the waits are spread as those of a decay.
 * @param flicker The pane.
 * @param from The earliest time.
 */
static void wait_from(MwuiFlicker *flicker, double from) {
    enum { STEPS = 1 << 16 };
    const double share = (double)roll(flicker, STEPS) / (double)STEPS;
    flicker->next = from - log(1.0 - share) * MWUI_FLICKER_WAIT_SECONDS;
    flicker->waits = true;
}

void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed) {
    *flicker = (MwuiFlicker){.seed = seed ? seed : 1u};
}

void mwui_flicker_land(MwuiFlicker *flicker) {
    start(flicker, MWUI_FLICKER_LAND_DIPS, flicker->now);
    flicker->heard = 1;
}

bool mwui_flicker_runs(const MwuiFlicker *flicker) {
    return flicker->count > 0;
}

bool mwui_flicker_step(MwuiFlicker *flicker, double seconds) {
    if (!flicker->waits && flicker->count == 0) {
        wait_from(flicker, flicker->now);
    }
    flicker->now += seconds;
    /* The glass starts down before the dip is at its deepest, so the burst is laid out that much ahead. */
    if (flicker->waits && flicker->now + MWUI_FLICKER_DIP_SECONDS >= flicker->next) {
        start(flicker, 1 + roll(flicker, MWUI_FLICKER_DIPS), flicker->next);
    }
    bool sounds = false;
    while (flicker->heard < flicker->count && flicker->now >= flicker->at[flicker->heard] - k_rounding_seconds) {
        flicker->heard++;
        sounds = true;
    }
    /* A burst is over once its last dip has cleared for every render that stands behind this step. */
    if (flicker->count > 0 && flicker->now - seconds > flicker->at[flicker->count - 1] + MWUI_FLICKER_DIP_SECONDS) {
        wait_from(flicker, flicker->at[flicker->count - 1] + MWUI_FLICKER_DIP_SECONDS + MWUI_FLICKER_REST_SECONDS);
        flicker->count = flicker->heard = 0;
    }
    return sounds;
}

float mwui_flicker_depth(const MwuiFlicker *flicker, double lag) {
    const double at = flicker->now - lag;
    float depth = 0.0f;
    /* Two dips side by side cross halfway, so their sum runs straight from one depth to the other. */
    for (int i = 0; i < flicker->count; i++) {
        depth += flicker->depths[i] * (float)fmax(1.0 - fabs(at - flicker->at[i]) / MWUI_FLICKER_DIP_SECONDS, 0.0);
    }
    return depth;
}
