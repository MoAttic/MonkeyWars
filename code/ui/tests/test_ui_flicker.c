/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static of a standing pane: the wait, the pulses, their spacing and their depth, as the cartridge steps them. */
#include "mwui_flicker.h"

#include "test_check.h"

enum { TICKS = 200000 };

/* A pane at rest keeps all its light, and every dim tick is one pulse, within the dips the cartridge rolls. */
static void pulses_and_waits(void) {
    MwuiFlicker pane;
    mwui_flicker_reset(&pane, 7u);
    Test_Check(mwui_flicker_level(&pane) == 1.0f, "a pane rests at full light");
    int pulses = 0, bursts = 0, in_burst = 0, last = 0, wrong = 0;
    for (int tick = 1; tick <= TICKS; tick++) {
        const bool sounds = mwui_flicker_step(&pane);
        const bool dim = pane.alpha != MWUI_FLICKER_REST;
        wrong += sounds != dim;
        if (!dim) {
            continue;
        }
        wrong += pane.alpha < MWUI_FLICKER_REST - MWUI_FLICKER_DIP_LEAST - MWUI_FLICKER_DIP_SPAN + 1;
        wrong += pane.alpha > MWUI_FLICKER_REST - MWUI_FLICKER_DIP_LEAST;
        const int gap = last ? tick - last : MWUI_FLICKER_WAIT_TICKS;
        /* a gap of one to three ticks stays in the burst, any other one waited out the rest */
        if (last && gap <= 3) {
            in_burst++;
        } else {
            wrong += gap < MWUI_FLICKER_WAIT_TICKS;
            bursts++;
            in_burst = 1;
        }
        wrong += in_burst > MWUI_FLICKER_PULSES;
        last = tick;
        pulses++;
    }
    Test_Check(wrong == 0, "every pulse is one dim tick, one to three ticks apart, and a burst waits fifty ticks");
    /* a wait of fifty ticks and a two in a hundred roll bring a burst about every hundred ticks */
    Test_Check(bursts > TICKS / 130 && bursts < TICKS / 80, "a burst comes about every hundred ticks");
    Test_Check(pulses > 2 * bursts && pulses < 4 * bursts, "a burst holds three pulses on the mean");
}

/* The burst of an arriving pane is dim at once and holds exactly the pulses asked. */
static void burst_on_arrival(void) {
    for (uint32_t seed = 1; seed <= 64; seed++) {
        MwuiFlicker pane;
        mwui_flicker_reset(&pane, seed);
        mwui_flicker_burst(&pane, MWUI_FLICKER_BURST_OPENED);
        Test_Check(mwui_flicker_level(&pane) < 0.75f && mwui_flicker_level(&pane) > 0.35f, "the burst dims at once");
        int more = 0;
        for (int tick = 0; tick < MWUI_FLICKER_WAIT_TICKS; tick++) {
            more += mwui_flicker_step(&pane);
        }
        Test_Check(more == MWUI_FLICKER_BURST_OPENED - 1, "the burst holds the pulses asked and then rests");
    }
}

/* Two panes stand in the same state, member for member. */
static bool same_state(const MwuiFlicker *a, const MwuiFlicker *b) {
    bool same = a->seed == b->seed && a->running == b->running && a->wait == b->wait && a->at == b->at &&
                a->count == b->count && a->alpha == b->alpha;
    for (int i = 0; i < MWUI_FLICKER_PULSES; i++) {
        same = same && a->hold[i] == b->hold[i] && a->value[i] == b->value[i];
    }
    return same;
}

/* One seed gives one run, and a seed of zero is no dead stream. */
static void seeded_runs(void) {
    MwuiFlicker a, b;
    mwui_flicker_reset(&a, 42u);
    mwui_flicker_reset(&b, 42u);
    int apart = 0;
    for (int tick = 0; tick < 2000; tick++) {
        apart += mwui_flicker_step(&a) != mwui_flicker_step(&b) || a.alpha != b.alpha;
    }
    Test_Check(apart == 0 && same_state(&a, &b), "one seed gives one run");
    mwui_flicker_reset(&a, 0u);
    int sounded = 0;
    for (int tick = 0; tick < 2000; tick++) {
        sounded += mwui_flicker_step(&a);
    }
    Test_Check(sounded > 0, "a seed of zero still crackles");
}

int main(void) {
    pulses_and_waits();
    burst_on_arrival();
    seeded_runs();
    return 0;
}
