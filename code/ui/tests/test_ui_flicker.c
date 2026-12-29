/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a pane: the bursts, their dips and gaps, the burst of steel that lands and the seeded run. */
#include "mwui_flicker.h"

#include "test_check.h"

enum { TICKS = 200000, MOST_GAP = 4096 };

/* Every dip stands for one tick and crackles, the dips of a burst lie one to three ticks apart and bursts keep their rest. */
static void bursts_follow_the_rule(void) {
    MwuiFlicker pane;
    mwui_flicker_reset(&pane, 7u);
    int wrong = 0, bursts = 0, dips = 0, since = MOST_GAP, seen[MWUI_FLICKER_DIPS + 1] = {0};
    float least = 1.0f, most = 0.0f;
    for (int tick = 0; tick < TICKS; tick++) {
        const bool sounds = mwui_flicker_step(&pane);
        wrong += sounds != (pane.depth > 0.0f);
        since++;
        if (!sounds) {
            continue;
        }
        if (since > MWUI_FLICKER_SPACING_MOST) {
            wrong += since <= MWUI_FLICKER_REST_TICKS;
            seen[dips]++;
            bursts++;
            dips = 0;
        }
        dips++;
        wrong += dips > MWUI_FLICKER_DIPS;
        since = 0;
        least = pane.depth < least ? pane.depth : least;
        most = pane.depth > most ? pane.depth : most;
    }
    Test_Check(wrong == 0, "a dip is one tick that crackles, and nothing crackles in the rest between bursts");
    for (int count = 1; count <= MWUI_FLICKER_DIPS; count++) {
        Test_Check(seen[count] > bursts / 10, "a burst has one to five dips, each count about as often");
    }
    Test_Check(least == (float)MWUI_FLICKER_DROP_LEAST / (float)MWUI_FLICKER_DROP_MOST && most == 1.0f,
               "a dip takes 30 to 69 off the light");
    /* A rest of 50 ticks, a chance of 2 in 100 for each tick after it and a burst of about 4: a start every 103 or so. */
    Test_Check(bursts > TICKS / 115 && bursts < TICKS / 92, "bursts come about every three and a half seconds");
}

/* Steel lands with four dips. The first is the thud's own, so three crackle, and the burst is over in 4 to 10 ticks. */
static void steel_lands_with_a_burst(void) {
    int shortest = MOST_GAP, longest = 0;
    for (uint32_t seed = 1; seed <= 400; seed++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, seed);
        Test_Check(!mwui_flicker_runs(&pane) && pane.depth == 0.0f, "a pane rests at first");
        mwui_flicker_land(&pane);
        Test_Check(mwui_flicker_runs(&pane) && pane.depth > 0.0f, "it dips on the tick the steel lands");
        int crackles = 0, ticks = 0;
        while (mwui_flicker_runs(&pane) && ticks < MOST_GAP) {
            crackles += mwui_flicker_step(&pane);
            ticks++;
        }
        Test_Check(crackles == MWUI_FLICKER_LAND_DIPS - 1 && pane.depth == 0.0f, "three dips crackle and the light is back");
        shortest = ticks < shortest ? ticks : shortest;
        longest = ticks > longest ? ticks : longest;
    }
    Test_Check(shortest == MWUI_FLICKER_LAND_DIPS && longest == (MWUI_FLICKER_LAND_DIPS - 1) * MWUI_FLICKER_SPACING_MOST + 1,
               "the burst takes 4 to 10 ticks");
}

/* One seed gives one run, another seed another one, and a seed of zero is no dead stream. */
static void seeded_runs(void) {
    MwuiFlicker a, b, c, none;
    mwui_flicker_reset(&a, 42u);
    mwui_flicker_reset(&b, 42u);
    mwui_flicker_reset(&c, 43u);
    mwui_flicker_reset(&none, 0u);
    int apart = 0, other = 0, crackles = 0;
    for (int tick = 0; tick < 2000; tick++) {
        const bool sounds = mwui_flicker_step(&a);
        apart += sounds != mwui_flicker_step(&b) || a.depth != b.depth || a.seed != b.seed;
        other += sounds != mwui_flicker_step(&c);
        crackles += mwui_flicker_step(&none);
    }
    Test_Check(apart == 0, "one seed gives one run");
    Test_Check(other > 0, "another seed gives another run");
    Test_Check(crackles > 0, "a seed of zero crackles too");
}

int main(void) {
    bursts_follow_the_rule();
    steel_lands_with_a_burst();
    seeded_runs();
    return 0;
}
