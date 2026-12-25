/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pace of the pipeline prewarm's draw loop (sys/sys_prewarm_pace.h), each branch. */
#include "sys/sys_prewarm_pace.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    const uint64_t step = SYS_PREWARM_STEP_NS, ms = 1000000u;
    check(sys_prewarm_batch(step, 5 * ms, 3, 0) == 0, "nothing remaining is no state");
    check(sys_prewarm_batch(step, 5 * ms, 0, 40) == 1, "a first frame with no pace carries one state");
    check(sys_prewarm_batch(step, 0, 4, 40) == 40, "a frame that took no time carries everything left");
    check(sys_prewarm_batch(step, 4000 * ms, 1, 40) == 1, "a state that takes seconds is a frame of its own");
    check(sys_prewarm_batch(step, step, 1, 40) == 1, "a state that takes a whole step is a frame of its own");
    check(sys_prewarm_batch(step, 10 * ms, 1, 40) == 4, "states of 10 ms make 4 to a 40 ms frame");
    check(sys_prewarm_batch(step, 20 * ms, 4, 40) == 8, "4 states in 20 ms make 8 to a frame");
    check(sys_prewarm_batch(step, 1 * ms, 1, 30) == 30, "a fast pace is held to what remains");
    check(sys_prewarm_batch(step, 1 * ms, 1, 1) == 1, "one remaining state is one state");

    /* a slow machine: 2 s a state is a frame each, a fast one: 84 states in 3 frames or fewer */
    uint32_t frames = 0, left = 84, last = 0;
    uint64_t took = 0;
    while (left) {
        const uint32_t n = sys_prewarm_batch(step, took, last, left);
        left -= n;
        last = n;
        took = n * (2 * ms / 10); /* 0.2 ms a state */
        ++frames;
    }
    check(frames <= 3, "a fast machine finishes in a few frames");
    frames = 0;
    left = 84;
    last = 0;
    took = 0;
    while (left) {
        const uint32_t n = sys_prewarm_batch(step, took, last, left);
        left -= n;
        last = n;
        took = (uint64_t)n * 2000 * ms;
        ++frames;
    }
    check(frames == 84, "a machine that takes 2 s a state draws a frame for each");

    check(!sys_prewarm_out_of_time(100 * ms, 100 * ms, SYS_PREWARM_BUDGET_NS), "no time spent is not out of time");
    check(!sys_prewarm_out_of_time(100 * ms + SYS_PREWARM_BUDGET_NS - 1, 100 * ms, SYS_PREWARM_BUDGET_NS),
          "just under the budget is not out of time");
    check(sys_prewarm_out_of_time(100 * ms + SYS_PREWARM_BUDGET_NS, 100 * ms, SYS_PREWARM_BUDGET_NS),
          "the budget spent is out of time");
    check(sys_prewarm_out_of_time(100 * ms + 9 * (uint64_t)SYS_PREWARM_BUDGET_NS, 100 * ms, SYS_PREWARM_BUDGET_NS),
          "past the budget is out of time");
    check(!sys_prewarm_out_of_time(50 * ms, 100 * ms, SYS_PREWARM_BUDGET_NS), "a clock that went back is not out of time");

    /* a frame that waits for the window's image gives up well before the loop's budget is gone */
    check(SYS_PREWARM_WINDOW_NS < SYS_PREWARM_BUDGET_NS, "the window wait is inside the budget");
    check(sys_prewarm_out_of_time(5 * ms + SYS_PREWARM_WINDOW_NS, 5 * ms, SYS_PREWARM_WINDOW_NS) &&
              !sys_prewarm_out_of_time(5 * ms + SYS_PREWARM_WINDOW_NS - 1, 5 * ms, SYS_PREWARM_WINDOW_NS),
          "the window wait ends at its limit");

    /* a step of one display period: 984 Hz carries few states, 37 Hz carries many */
    const uint64_t fast_step = 1000000000ull / 984u, slow_step = 1000000000ull / 37u;
    check(sys_prewarm_batch(fast_step, 2 * ms, 4, 40) == 2, "a 984 Hz step carries 2 states of half a millisecond");
    check(sys_prewarm_batch(slow_step, 2 * ms, 4, 60) == 54, "a 37 Hz step carries 54 states of half a millisecond");
    check(sys_prewarm_batch(fast_step, 30 * ms, 1, 7) == 1, "a slow state is a frame of its own at 984 Hz");
    check(sys_prewarm_batch(slow_step, 30 * ms, 1, 7) == 1, "a slow state is a frame of its own at 37 Hz");

    if (failures)
        return EXIT_FAILURE;
    puts("sys_prewarm_pace: ok");
    return EXIT_SUCCESS;
}
