/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a pane: the bursts, their dips and gaps, the burst of steel that lands, the seeded run and the hard cut. */
#include "mwui_flicker.h"

#include <math.h>
#include <stdlib.h>

#include "test_check.h"

/* The pane is stepped finely enough that a step holds one dip at most. */
#define FINE (1.0 / 240.0)
enum { MOST_STEPS = 1000000 };

/* Every dip crackles once, the dips of a burst lie one to three lengths apart and bursts keep their rest. */
static void bursts_follow_the_rule(void) {
    enum { STEPS = 1000000 };
    MwuiFlicker pane;
    mwui_flicker_reset(&pane, 7u);
    int wrong = 0, bursts = 0, dips = 0, seen[MWUI_FLICKER_DIPS + 1] = {0};
    double since = 1e9;
    float least = 1.0f, most = 0.0f;
    for (int step = 0; step < STEPS; step++) {
        since += FINE;
        const float depth = mwui_flicker_depth(&pane, 0.0);
        wrong += depth < 0.0f || depth > 1.0f;
        if (!mwui_flicker_step(&pane, FINE)) {
            continue;
        }
        if (since > MWUI_FLICKER_SPACING_MOST * MWUI_FLICKER_DIP_SECONDS + 2.0 * FINE) {
            wrong += since < MWUI_FLICKER_REST_SECONDS;
            seen[dips]++;
            bursts++;
            dips = 0;
        } else {
            wrong += since < MWUI_FLICKER_DIP_SECONDS - 2.0 * FINE;
        }
        dips++;
        wrong += dips > MWUI_FLICKER_DIPS;
        since = 0.0;
        const float drop = pane.depths[pane.heard - 1];
        least = fminf(least, drop);
        most = fmaxf(most, drop);
    }
    Test_Check(wrong == 0, "the dips of a burst keep their spacing, and nothing crackles in the rest between bursts");
    for (int count = 1; count <= MWUI_FLICKER_DIPS; count++) {
        Test_Check(seen[count] > bursts / 10, "a burst has one to five dips, each count about as often");
    }
    Test_Check(least == (float)MWUI_FLICKER_DROP_LEAST / (float)MWUI_FLICKER_DROP_MOST && most == 1.0f,
               "a dip takes 30 to 69 off the light");
    /* A rest, a wait of as long on average and a burst: a start every three and a half seconds or so. */
    Test_Check(bursts > STEPS * FINE / 3.9 && bursts < STEPS * FINE / 3.1, "bursts come about every three and a half seconds");
}

/* Steel lands with four dips. The first is the thud's own, so three crackle, and the last is over in 3 to 9 lengths of a dip. */
static void steel_lands_with_a_burst(void) {
    double shortest = 1e9, longest = 0.0;
    for (uint32_t seed = 1; seed <= 400; seed++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, seed);
        Test_Check(!mwui_flicker_runs(&pane) && mwui_flicker_depth(&pane, 0.0) == 0.0f, "a pane rests at first");
        mwui_flicker_land(&pane);
        Test_Check(mwui_flicker_runs(&pane) && mwui_flicker_depth(&pane, 0.0) > 0.4f, "it dips as the steel lands");
        int crackles = 0;
        double time = 0.0, last = 0.0;
        for (int step = 0; mwui_flicker_runs(&pane) && step < MOST_STEPS; step++) {
            const bool sounds = mwui_flicker_step(&pane, FINE);
            time += FINE;
            crackles += sounds;
            last = sounds ? time : last;
        }
        Test_Check(crackles == MWUI_FLICKER_LAND_DIPS - 1 && mwui_flicker_depth(&pane, 0.0) == 0.0f,
                   "three dips crackle and the light is back");
        shortest = fmin(shortest, last);
        longest = fmax(longest, last);
    }
    const double least = (MWUI_FLICKER_LAND_DIPS - 1) * MWUI_FLICKER_DIP_SECONDS;
    Test_Check(fabs(shortest - least) < 2.0 * FINE && fabs(longest - least * MWUI_FLICKER_SPACING_MOST) < 2.0 * FINE,
               "the burst takes 3 to 9 lengths of a dip");
}

/* One seed gives one run at every step length, another seed another one, and a seed of zero is no dead stream. */
static void seeded_runs(void) {
    enum { SECONDS = 60, RATES = 4 };
    static const int rates[RATES] = {30, 60, 144, 1000};
    int crackles[RATES] = {0}, other = 0, none = 0;
    for (int r = 0; r < RATES; r++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, 42u);
        for (int step = 0; step < SECONDS * rates[r]; step++) {
            crackles[r] += mwui_flicker_step(&pane, 1.0 / rates[r]);
        }
    }
    MwuiFlicker b, zero;
    mwui_flicker_reset(&b, 43u);
    mwui_flicker_reset(&zero, 0u);
    double first = -1.0, second = -1.0;
    for (int step = 0; step < SECONDS * 60; step++) {
        const bool sounds = mwui_flicker_step(&b, 1.0 / 60.0);
        other += sounds;
        second = sounds && second < 0.0 ? b.now : second;
        none += mwui_flicker_step(&zero, 1.0 / 60.0);
    }
    MwuiFlicker a;
    mwui_flicker_reset(&a, 42u);
    for (int step = 0; first < 0.0 && step < SECONDS * 60; step++) {
        first = mwui_flicker_step(&a, 1.0 / 60.0) ? a.now : first;
    }
    for (int r = 1; r < RATES; r++) {
        Test_Check(abs(crackles[r] - crackles[0]) <= 1, "one seed gives one run at every rate");
    }
    Test_Check(other > 0 && first != second, "another seed gives another run");
    Test_Check(none > 0, "a seed of zero crackles too");
}

/* A dip is a hard cut: at any render rate the light is at rest or at the full depth of a dip, for the length of one, and never on
 * the way between. */
static void a_dip_is_a_hard_cut(void) {
    static const int renders[] = {60, 144, 240, 1000};
    for (size_t r = 0; r < sizeof renders / sizeof renders[0]; r++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, 9u);
        mwui_flicker_land(&pane);
        const double tick = 1.0 / 60.0, from = pane.at[0], gap = pane.at[1] - pane.at[0];
        const float depth = pane.depths[0];
        double dark = 0.0;
        for (int step = 0; step < (int)lround(gap / tick); step++) {
            (void)mwui_flicker_step(&pane, tick);
            const int shown = (int)lround(tick * renders[r]);
            for (int render = 1; render <= shown; render++) {
                const double lag = fmax(tick - (double)render / renders[r], 0.0);
                if (pane.now - lag >= from + gap - 1e-6) {
                    continue;
                }
                const float seen = mwui_flicker_depth(&pane, lag);
                Test_Check(seen == 0.0f || seen == depth, "the light is cut, never faded");
                dark += seen > 0.0f ? 1.0 / renders[r] : 0.0;
            }
        }
        Test_Check(depth >= (float)MWUI_FLICKER_DROP_LEAST / (float)MWUI_FLICKER_DROP_MOST &&
                       fabs(dark - MWUI_FLICKER_DIP_SECONDS) <= 1.0 / 60.0 + 1e-6,
                   "for one thirtieth of a second");
    }
}

int main(void) {
    bursts_follow_the_rule();
    steel_lands_with_a_burst();
    seeded_runs();
    a_dip_is_a_hard_cut();
    return 0;
}
