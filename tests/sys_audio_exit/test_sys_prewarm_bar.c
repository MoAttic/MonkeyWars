/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The loading bar of the pipeline prewarm (sys/sys_prewarm_bar.h): the step count, the split of the states over the steps
 * and the layout of the bar on targets of every size, each branch. */
#include "sys/sys_prewarm_bar.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    /* steps: none is one, few states are a step each, many are eight */
    check(sys_prewarm_steps(0) == 1, "no states is one step");
    check(sys_prewarm_steps(1) == 1 && sys_prewarm_steps(5) == 5, "a few states are a step each");
    check(sys_prewarm_steps(8) == 8 && sys_prewarm_steps(63) == 8, "many states are eight steps");

    /* the ranges of the steps cover each state once, in order, with no gap */
    const uint32_t totals[] = {0, 1, 5, 8, 63, 64};
    for (unsigned t = 0; t < sizeof totals / sizeof totals[0]; ++t) {
        const uint32_t states = totals[t], steps = sys_prewarm_steps(states);
        uint32_t next = 0;
        for (uint32_t step = 0; step < steps; ++step) {
            uint32_t first, count;
            sys_prewarm_step_range(states, steps, step, &first, &count);
            check(first == next, "each step starts where the one before ended");
            next = first + count;
        }
        check(next == states, "the steps cover every state");
    }
    uint32_t first = 7, count = 7;
    sys_prewarm_step_range(63, 8, 8, &first, &count);
    check(first == 63 && count == 0, "the step after the last draws no state");
    first = 7;
    count = 7;
    sys_prewarm_step_range(63, 0, 0, &first, &count);
    check(first == 63 && count == 0, "no steps draws no state");

    /* an empty target has no bar */
    SysPrewarmBar bar = sys_prewarm_bar(0, 1080, 1, 2);
    check(bar.track.width == 0 && bar.fill.width == 0, "no width, no bar");
    bar = sys_prewarm_bar(1920, 0, 1, 2);
    check(bar.track.height == 0 && bar.fill.width == 0, "no height, no bar");

    /* 1920 by 1080: 40 percent wide, 2.5 percent high, centred, foot 8 percent up */
    bar = sys_prewarm_bar(1920, 1080, 0, 8);
    check(bar.track.width == 768 && bar.track.height == 27, "the bar is 768 by 27 at 1080p");
    check(bar.track.x == (1920 - 768) / 2, "the bar is centred");
    check(bar.track.y == 1080 - 86 - 27, "the foot is 8 percent above the bottom");
    check(bar.fill.width == 0, "step 0 is an empty fill");
    check(bar.fill.x > bar.track.x && bar.fill.y > bar.track.y, "the fill sits inside the border");
    check(bar.fill.height == 27 - 2 * (27 / 5), "the fill is the track less the border");
    const uint32_t inner = 768 - 2 * (27 / 5);
    bar = sys_prewarm_bar(1920, 1080, 4, 8);
    check(bar.fill.width == inner / 2, "half the steps fill half the bar");
    bar = sys_prewarm_bar(1920, 1080, 8, 8);
    check(bar.fill.width == inner, "all the steps fill the bar");
    bar = sys_prewarm_bar(1920, 1080, 9, 8);
    check(bar.fill.width == inner, "past the last step is a full bar");
    bar = sys_prewarm_bar(1920, 1080, 3, 0);
    check(bar.fill.width == 0, "no steps is an empty fill");
    check(bar.fill.x + (int32_t)bar.fill.width <= bar.track.x + (int32_t)bar.track.width, "the fill stays in the track");

    /* a small target takes the minimum width and height */
    bar = sys_prewarm_bar(200, 100, 1, 2);
    check(bar.track.width == 120 && bar.track.height == 10, "the minimum bar is 120 by 10");
    check(bar.track.y == 100 - 8 - 10, "the minimum bar keeps its foot");
    /* a target narrower than the minimum is filled edge to edge */
    bar = sys_prewarm_bar(80, 100, 1, 2);
    check(bar.track.width == 80 && bar.track.x == 0, "a narrow target is the whole width");
    /* a target shorter than the minimum bar is covered by it */
    bar = sys_prewarm_bar(1920, 8, 1, 2);
    check(bar.track.height == 8 && bar.track.y == 0, "a short target clamps the height");
    /* a bar too small for a border has a track and no fill */
    bar = sys_prewarm_bar(2, 2, 1, 2);
    check(bar.track.width == 2 && bar.track.height == 2 && bar.fill.width == 0 && bar.fill.height == 0,
          "a tiny bar has no fill");
    bar = sys_prewarm_bar(1920, 2, 1, 2);
    check(bar.track.height == 2 && bar.fill.height == 0, "a bar too short for a border has no fill");

    if (failures)
        return EXIT_FAILURE;
    puts("sys_prewarm_bar: ok");
    return EXIT_SUCCESS;
}
