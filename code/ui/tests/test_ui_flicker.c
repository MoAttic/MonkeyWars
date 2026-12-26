/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a standing pane: the wait, the dips of a burst, their depth and their rhythm, against the original's. */
#include "mwui_flicker.h"

#include "test_check.h"

enum { TICKS = 200000, LONGEST_BURST = 20 };

/* What a long run of a pane showed. */
typedef struct {
    int bursts, dips, dark_ticks, longest, sharp, slow, wrong;
    float deepest, shallowest;
} Run;

/* Runs a pane and counts its bursts: a burst starts after a rest of the whole wait, and each dip starts with a sound. */
static Run run_pane(uint32_t seed) {
    MwuiFlicker pane;
    Run run = {.shallowest = 1.0f};
    mwui_flicker_reset(&pane, seed);
    int rest = 0, began = 0, dip = 0;
    float peak = 0.0f;
    for (int tick = 1; tick <= TICKS; tick++) {
        const bool sounds = mwui_flicker_step(&pane);
        run.wrong += pane.depth < 0.0f || pane.depth > 1.0f || (sounds && !(pane.depth > 0.0f));
        if (sounds || !(pane.depth > 0.0f)) {
            run.sharp += dip == 1 || dip == 2;
            run.wrong += (dip == 1 || dip == 2) && peak < 0.94f - 1e-6f;
            run.slow += dip >= MWUI_FLICKER_SLOW_LEAST;
            run.wrong += dip == MWUI_FLICKER_SLOW_LEAST - 1 || dip >= MWUI_FLICKER_SLOW_LEAST + MWUI_FLICKER_SLOW_SPAN;
            if (dip > 0) {
                run.deepest = peak > run.deepest ? peak : run.deepest;
                run.shallowest = peak < run.shallowest ? peak : run.shallowest;
            }
            dip = 0;
            peak = 0.0f;
        }
        if (!(pane.depth > 0.0f)) {
            rest++;
            continue;
        }
        if (rest >= MWUI_FLICKER_WAIT_TICKS) {
            run.wrong += !sounds;
            run.bursts++;
            began = tick;
        } else {
            run.wrong += rest >= MWUI_FLICKER_GAP_SPAN;
        }
        rest = 0;
        run.dips += sounds;
        run.dark_ticks++;
        dip++;
        peak = pane.depth > peak ? pane.depth : peak;
        run.longest = tick - began + 1 > run.longest ? tick - began + 1 : run.longest;
    }
    return run;
}

/* The rhythm and the shape over many bursts: about one every three and a half seconds, sharp dips and slow ones mixed. */
static void bursts_are_uneven(void) {
    const Run run = run_pane(7u);
    Test_Check(run.wrong == 0, "a dip starts with a sound and keeps its length, a sharp one is close to the full depth, and a burst waits first");
    Test_Check(run.bursts > TICKS / 115 && run.bursts < TICKS / 95, "a burst comes about every 105 ticks, 3.5 seconds");
    Test_Check(2 * run.dips > 3 * run.bursts && 2 * run.dips < 5 * run.bursts, "a burst holds about two dips");
    Test_Check(run.longest <= LONGEST_BURST, "no burst is longer than 40 frames at 60 a second");
    Test_Check(run.sharp > run.slow && run.slow > run.bursts / 3, "sharp dips are the most, and slow ones are common");
    Test_Check(run.deepest > 0.99f && run.shallowest > 0.34f && run.shallowest < 0.37f, "the slow dips differ in depth");
}

/* A pane that arrives stands calm for its whole wait. */
static void arrives_calm(void) {
    for (uint32_t seed = 0; seed <= 64; seed++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, seed);
        Test_Check(pane.depth == 0.0f && pane.seed != 0u, "a pane rests at first, and a seed of zero is no dead stream");
        int early = 0;
        for (int tick = 0; tick < MWUI_FLICKER_WAIT_TICKS; tick++) {
            early += mwui_flicker_step(&pane) || pane.depth != 0.0f;
        }
        Test_Check(early == 0, "nothing crackles before the wait is over");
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
    bursts_are_uneven();
    arrives_calm();
    seeded_runs();
    return 0;
}
