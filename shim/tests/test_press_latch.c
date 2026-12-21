/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The press latch (input/native_press_latch.h): a press lives until the game commits a sample holding it, so no tap is lost
 * when the game commits every second retrace (30 game frames a second on 60 Hz retraces). Checked three ways: against the
 * rules it replaced, bit for bit over a million random steps; for zero loss over every commit rate and phase; and against
 * a latest-snapshot-only read, which does lose taps, so the loss check is not vacuous. */
#include "../../code/input/native_press_latch.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL:%d:%s\n", __LINE__, #x); exit(1); } } while (0)

static uint64_t Mix(uint64_t *seed) {
    *seed = *seed * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
    return *seed >> 24;
}

/* The three rules as they stood in native_input.c before the latch moved out, written out again here. */
typedef struct {
    uint16_t pending, sampled, snapshot;
} Old;

static void OldPublish(Old *o, uint16_t now, int accept) {
    if (accept)
        o->pending = (uint16_t)(o->pending | (now & ~o->snapshot));
    else {
        o->pending = 0;
        o->sampled = 0;
    }
    o->snapshot = now;
}

static uint16_t OldRead(Old *o) {
    o->sampled = o->pending;
    return (uint16_t)(o->snapshot | o->sampled);
}

static void OldConsume(Old *o, uint16_t buttons) {
    const uint16_t consumed = (uint16_t)(buttons & o->sampled);
    o->pending = (uint16_t)(o->pending & ~consumed);
    o->sampled = (uint16_t)(o->sampled & ~consumed);
}

static void TestMatchesOldRules(void) {
    uint64_t seed = 99, consumes = 0;
    Old old = {0};
    NativePressLatch latch = {0};
    uint16_t snapshot = 0, last_read = 0;
    for (uint32_t step = 0; step < 1000000; ++step) {
        const uint64_t op = Mix(&seed) % 10;
        if (op < 5) {
            const uint16_t first = (uint16_t)Mix(&seed);
            const uint16_t now = (uint16_t)(first & (uint16_t)Mix(&seed));
            const int accept = Mix(&seed) % 10 != 0;
            native_press_latch_publish(&latch, snapshot, now, accept);
            snapshot = now;
            OldPublish(&old, now, accept);
        } else if (op < 8) {
            last_read = (uint16_t)(snapshot | native_press_latch_read(&latch));
            CHECK(last_read == OldRead(&old));
        } else {
            const uint16_t buttons = op == 8 ? last_read : (uint16_t)Mix(&seed);
            native_press_latch_consume(&latch, buttons);
            OldConsume(&old, buttons);
            consumes++;
        }
        CHECK(latch.pending == old.pending && latch.sampled == old.sampled);
    }
    CHECK(latch.frame == consumes);
}

/* One run: the pad changes every retrace (60 Hz), the game commits every `period` retraces from `phase`. Taps last 1 to 3
 * retraces and are 1 to 5 retraces apart. Returns the taps, how many the first commit at or after the press saw, how many
 * a latest-snapshot-only read would have seen, and how many reads showed a press nobody made. */
typedef struct {
    uint32_t taps, windows, seen, naive_seen, ghosts; /* windows: commits that had a tap pressed since the one before */
    uint64_t commits;
} Outcome;

static Outcome Run(uint32_t period, uint32_t phase, uint64_t seed, uint32_t retraces) {
    enum { A = 0x8000 };
    Outcome out = {0};
    NativePressLatch latch = {0};
    uint16_t snapshot = 0;
    uint32_t until = 0, gap = 1 + (uint32_t)(Mix(&seed) % 5);
    int pressed = 0, waiting_for_commit = 0;
    for (uint32_t r = 0; r < retraces; ++r) {
        /* The pad of this retrace. */
        if (until == 0) {
            pressed = !pressed;
            until = pressed ? 1 + (uint32_t)(Mix(&seed) % 3) : gap;
            if (!pressed)
                gap = 1 + (uint32_t)(Mix(&seed) % 5);
        }
        until--;
        const uint16_t now = pressed ? A : 0;
        if (now & ~snapshot) {
            out.taps++;
            waiting_for_commit = 1;
        }
        native_press_latch_publish(&latch, snapshot, now, 1);
        snapshot = now;
        if (r % period == phase) { /* the game commits */
            const uint16_t sample = (uint16_t)(snapshot | native_press_latch_read(&latch));
            if (waiting_for_commit) {
                out.windows++;
                if (sample & A)
                    out.seen++;
                if (snapshot & A)
                    out.naive_seen++;
            } else if ((sample & A) && !(snapshot & A)) {
                out.ghosts++; /* a press with no tap pressed since the last commit */
            }
            waiting_for_commit = 0;
            native_press_latch_consume(&latch, (uint16_t)(sample & A));
            out.commits++;
        }
    }
    if (waiting_for_commit) /* a tap pressed after the last commit has had no commit to be seen by yet */
        out.taps--;
    CHECK(latch.frame == out.commits);
    return out;
}

static void TestZeroLossAtEveryRate(void) {
    uint32_t taps30 = 0, lost_naive30 = 0, lost30 = 0;
    for (uint32_t period = 1; period <= 6; ++period)
        for (uint32_t phase = 0; phase < period; ++phase)
            for (uint64_t seed = 1; seed <= 200; ++seed) {
                const Outcome o = Run(period, phase, seed * 7919 + period * 31 + phase, 3000);
                CHECK(o.taps > 100);
                CHECK(o.ghosts == 0);
                /* The latch loses nothing: every commit that has a tap pressed since the one before sees it. Up to two
                 * retraces between commits no two taps can share such a window (a tap needs a release before the next),
                 * so every single tap is seen. Past that, taps that share a window are one press to the game. */
                CHECK(o.seen == o.windows);
                if (period <= 2)
                    CHECK(o.windows == o.taps && o.seen == o.taps);
                if (period == 2) { /* 30 game frames a second on 60 Hz retraces */
                    taps30 += o.taps;
                    lost30 += o.taps - o.seen;
                    lost_naive30 += o.taps - o.naive_seen;
                }
            }
    printf("press latch at 30 game frames a second on 60 Hz retraces: %u taps, %u lost with the latch, %u lost reading only the newest snapshot\n",
           taps30, lost30, lost_naive30);
    CHECK(lost30 == 0);
    CHECK(lost_naive30 > 0);
}

static void TestFrameNumber(void) {
    NativePressLatch latch = {0};
    CHECK(latch.frame == 0);
    native_press_latch_publish(&latch, 0, 1, 1);
    (void)native_press_latch_read(&latch);
    CHECK(latch.frame == 0); /* a read is not a commit */
    native_press_latch_consume(&latch, 1);
    native_press_latch_consume(&latch, 0);
    CHECK(latch.frame == 2 && latch.pending == 0);
    /* A press that arrives after the read is not consumed by a commit that could not have seen it. */
    native_press_latch_publish(&latch, 0, 2, 1);
    native_press_latch_consume(&latch, 2);
    CHECK(latch.pending == 2);
    /* A port that takes no input drops everything. */
    native_press_latch_publish(&latch, 2, 2, 0);
    CHECK(latch.pending == 0 && latch.sampled == 0);
}

int main(void) {
    TestMatchesOldRules();
    TestZeroLossAtEveryRate();
    TestFrameNumber();
    return 0;
}
