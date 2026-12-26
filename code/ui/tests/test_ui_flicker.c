/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a standing pane: the gap, the even rise and fall of a pulse and the seeded run. */
#include "mwui_flicker.h"

#include "test_check.h"

enum { TICKS = 200000 };

/* Every pulse rises in quarters to its peak and falls back the same way, and the gaps stay in the measured range. */
static void pulses_are_even_and_gaps_are_not(void) {
    static const float shape[2 * MWUI_FLICKER_RISE_TICKS] = {0.25f, 0.5f, 0.75f, 1.0f, 0.75f, 0.5f, 0.25f, 0.0f};
    MwuiFlicker pane;
    mwui_flicker_reset(&pane, 7u);
    int since = -1, last = 0, wrong = 0, pulses = 0, least = TICKS, most = 0;
    for (int tick = 1; tick <= TICKS; tick++) {
        const bool sounds = mwui_flicker_step(&pane);
        if (sounds) {
            if (pulses++ > 0) {
                least = tick - last < least ? tick - last : least;
                most = tick - last > most ? tick - last : most;
            }
            last = tick;
            since = 0;
        }
        const bool running = since >= 0 && since < 2 * MWUI_FLICKER_RISE_TICKS;
        wrong += pane.depth != (running ? shape[since] : 0.0f);
        since += since >= 0;
    }
    Test_Check(wrong == 0, "a pulse rises in four ticks, falls in four and rests");
    Test_Check(least == MWUI_FLICKER_GAP_LEAST && most == MWUI_FLICKER_GAP_MOST,
               "the gaps run from 237 to 335 frames of the original");
    Test_Check(pulses > TICKS / MWUI_FLICKER_GAP_MOST, "pulses keep coming");
}

/* A pane that arrives stands calm for a whole gap. */
static void arrives_calm(void) {
    for (uint32_t seed = 0; seed <= 64; seed++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, seed);
        Test_Check(pane.depth == 0.0f && pane.seed != 0u, "a pane rests at first, and a seed of zero is no dead stream");
        int early = 0;
        for (int tick = 0; tick < MWUI_FLICKER_GAP_LEAST; tick++) {
            early += mwui_flicker_step(&pane) || pane.depth != 0.0f;
        }
        Test_Check(early == 0, "nothing crackles before the gap is over");
    }
}

/* One seed gives one run, and another seed another one. */
static void seeded_runs(void) {
    MwuiFlicker a, b, c;
    mwui_flicker_reset(&a, 42u);
    mwui_flicker_reset(&b, 42u);
    mwui_flicker_reset(&c, 43u);
    int apart = 0, other = 0;
    for (int tick = 0; tick < 2000; tick++) {
        const bool sounds = mwui_flicker_step(&a);
        apart += sounds != mwui_flicker_step(&b) || a.depth != b.depth || a.seed != b.seed;
        other += sounds != mwui_flicker_step(&c);
    }
    Test_Check(apart == 0, "one seed gives one run");
    Test_Check(other > 0, "another seed gives another run");
}

int main(void) {
    pulses_are_even_and_gaps_are_not();
    arrives_calm();
    seeded_runs();
    return 0;
}
