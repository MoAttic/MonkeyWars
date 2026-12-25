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
 * Rolls a fresh burst without starting it.
 * @param flicker The pane.
 * @param pulses The pulses to roll, 0 for a number rolled too.
 */
static void roll_burst(MwuiFlicker *flicker, int pulses) {
    flicker->running = false;
    flicker->at = 0;
    flicker->count = pulses > 0 ? pulses : roll(flicker, MWUI_FLICKER_PULSES) + 1;
    if (flicker->count > MWUI_FLICKER_PULSES) {
        flicker->count = MWUI_FLICKER_PULSES;
    }
    for (int i = 0; i < flicker->count; i++) {
        flicker->hold[i] = roll(flicker, 3) + 1;
        flicker->value[i] = MWUI_FLICKER_REST - (MWUI_FLICKER_DIP_LEAST + roll(flicker, MWUI_FLICKER_DIP_SPAN));
    }
}

void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed) {
    *flicker = (MwuiFlicker){.seed = seed ? seed : 1u, .alpha = MWUI_FLICKER_REST};
    roll_burst(flicker, 0);
}

void mwui_flicker_burst(MwuiFlicker *flicker, int pulses) {
    roll_burst(flicker, pulses);
    flicker->running = true;
    flicker->alpha = flicker->value[0];
}

bool mwui_flicker_step(MwuiFlicker *flicker) {
    if (!flicker->running) {
        flicker->alpha = MWUI_FLICKER_REST;
        flicker->wait = flicker->wait > 1 ? flicker->wait - 1 : 0;
        if (flicker->wait > 0 || roll(flicker, 100) >= MWUI_FLICKER_CHANCE) {
            return false;
        }
        flicker->running = true;
        flicker->alpha = flicker->value[flicker->at];
        return true;
    }
    flicker->alpha = MWUI_FLICKER_REST;
    if (--flicker->hold[flicker->at] > 0 && flicker->at + 1 < flicker->count) {
        return false;
    }
    if (++flicker->at >= flicker->count) {
        roll_burst(flicker, 0);
        flicker->wait = MWUI_FLICKER_WAIT_TICKS;
        return false;
    }
    flicker->alpha = flicker->value[flicker->at];
    return true;
}

float mwui_flicker_level(const MwuiFlicker *flicker) {
    return (float)flicker->alpha / (float)MWUI_FLICKER_REST;
}
