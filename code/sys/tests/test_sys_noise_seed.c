/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seed of the animated noise alpha compare (sys/sys_noise_seed.h): its progression over time. */
#include "sys/sys_noise_seed.h"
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
    const uint64_t step = SYS_NOISE_STEP_NS;
    check(sys_noise_seed(0) == 0, "the clock at zero is seed zero");
    check(sys_noise_seed(step - 1) == 0, "a time inside the first step keeps seed zero");
    check(sys_noise_seed(step) == 1, "one step on is the next seed");
    check(sys_noise_seed(step * 7 + 5) == 7, "a time inside the eighth step is seed seven");
    /* consecutive 30 hertz frames never repeat a seed, so the static moves every frame */
    uint32_t last = sys_noise_seed(0);
    int moved = 0;
    for (uint64_t f = 1; f <= 300; ++f) {
        const uint32_t now = sys_noise_seed(f * step + step / 2);
        moved += now != last;
        last = now;
    }
    check(moved == 300, "300 frames at 30 hertz show 300 different seeds");
    /* a 240 hertz render shows one seed for about eight frames, so the speed does not follow the render rate */
    int distinct = 0;
    last = sys_noise_seed(0);
    for (uint64_t f = 1; f <= 240; ++f) {
        const uint32_t now = sys_noise_seed(f * 1000000000ull / 240u);
        distinct += now != last;
        last = now;
    }
    check(distinct >= 29 && distinct <= 31, "one second at 240 hertz still steps the seed about 30 times");
    check(sys_noise_seed(step * SYS_NOISE_SEED_RANGE) == 0, "the seed wraps to zero");
    check(sys_noise_seed(UINT64_MAX) < SYS_NOISE_SEED_RANGE, "the seed stays in range at the end of the clock");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
