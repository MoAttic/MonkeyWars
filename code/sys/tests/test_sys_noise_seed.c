/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seed of the animated noise alpha compare (sys/sys_noise_seed.h): what a draw stores and what
 * a frame loads. */
#include "sys/sys_noise_seed.h"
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
    check(Sys_NoiseSeed() == 0, "the seed is zero before the first set");
    Sys_NoiseSeedSet(0x12345678u);
    check(Sys_NoiseSeed() == 0x1234u, "the seed is the top half of the draw");
    check(Sys_NoiseSeed() == 0x1234u, "a second load of one frame shows the same seed");
    Sys_NoiseSeedSet(0x1234FFFFu);
    check(Sys_NoiseSeed() == 0x1234u, "the low half of a draw does not count");
    Sys_NoiseSeedSet(UINT32_MAX);
    check(Sys_NoiseSeed() == SYS_NOISE_SEED_RANGE - 1u, "the largest draw stays in range");
    Sys_NoiseSeedSet(0);
    check(Sys_NoiseSeed() == 0, "a later set replaces the seed");
    /* A second of draws at 984 Hz and at 37 Hz: every one lands in range and is the top half. */
    static const uint32_t rates[] = {984, 37};
    for (size_t r = 0; r < 2; ++r)
        for (uint32_t i = 0; i < rates[r]; ++i) {
            const uint32_t draw = i * UINT32_C(2654435761);
            Sys_NoiseSeedSet(draw);
            check(Sys_NoiseSeed() == draw / SYS_NOISE_SEED_RANGE, "the same draw gives the same seed");
        }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
