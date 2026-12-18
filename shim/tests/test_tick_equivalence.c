/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shim's loop clock (boot/loop_clock.h N64cLoopClock) and a native one (qcommon Com_TickClock, Com_TickAdvance) run
 * the same way: for any speed, step budget and wall trace they give the same tick count, the same presentation fraction,
 * the same dropped time and the same remainder, bit for bit. The loop's speed to rate mapping, its wall anchoring and its
 * stall clamp are held to the native clock's. Speed 0 (uncapped, no wall pacing) is not a clock and stays in the loop. */
#include "../boot/loop_clock.h"
#include "qcommon/com_public.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL:%d:%s\n", __LINE__, #x); exit(1); } } while (0)

static uint64_t Mix(uint64_t *seed) {
    *seed = *seed * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
    return *seed >> 20;
}

/* One wall delta of a trace: steady 60 Hz, jitter, a zero, a late frame, a stall past the 250 ms clamp, a huge gap. */
static uint64_t Delta(uint64_t *seed, uint64_t n, int mode) {
    switch (mode) {
    case 0:
        return 16666667;
    case 1:
        return Mix(seed) % 40000000;
    default:
        break;
    }
    const uint64_t r = Mix(seed) % 100;
    if (r < 3)
        return 0;
    if (r < 6)
        return 400000000 + Mix(seed) % 100000000;
    if (n % 5003 == 0)
        return UINT64_C(10000000000);
    return 1000000 + Mix(seed) % 60000000;
}

int main(void) {
    static const uint32_t speeds[] = {1, 2, 3, 4, 8, 16, 100, 1000};
    static const uint32_t budgets[] = {1, 2, 8, 32};
    uint64_t compared = 0, total_steps = 0, dropped = 0;
    for (size_t s = 0; s < sizeof speeds / sizeof *speeds; ++s)
        for (size_t b = 0; b < sizeof budgets / sizeof *budgets; ++b)
            for (int mode = 0; mode < 3; ++mode) {
                N64cLoopClock shim;
                Com_TickClock native;
                n64c_loop_clock_init(&shim, speeds[s], 0);
                CHECK(Com_TickInitRational(&native, (uint32_t)OS_VI_NTSC_HZ_NUM * speeds[s], (uint32_t)OS_VI_NTSC_HZ_DEN));
                uint64_t seed = (uint64_t)speeds[s] * 977 + budgets[b] * 31 + (uint64_t)mode, now = 0;
                for (uint64_t n = 1; n <= 100000; ++n) {
                    const uint64_t delta = Delta(&seed, n, mode);
                    now += delta;
                    const N64cLoopStep a = n64c_loop_clock_advance(&shim, now, budgets[b]);
                    const Com_TickResult c = Com_TickAdvance(&native, delta, budgets[b]);
                    CHECK(a.steps == c.steps);
                    CHECK(a.alpha == c.alpha);
                    CHECK(a.dropped_ns == c.dropped_ns);
                    CHECK(shim.tick.ticks == native.ticks);
                    CHECK(shim.tick.accumulator == native.accumulator);
                    CHECK(a.alpha >= 0.0 && a.alpha < 1.0);
                    total_steps += c.steps;
                    dropped += c.dropped_ns;
                    compared++;
                }
            }
    /* The interpolation helpers read the same fields, so the presentation fraction the loop uses is the native one. */
    N64cLoopClock shim;
    Com_TickClock native;
    n64c_loop_clock_init(&shim, 1, 0);
    CHECK(Com_TickInitRational(&native, (uint32_t)OS_VI_NTSC_HZ_NUM, (uint32_t)OS_VI_NTSC_HZ_DEN));
    (void)n64c_loop_clock_advance(&shim, 10000000, 8);
    (void)Com_TickAdvance(&native, 10000000, 8);
    CHECK(n64c_loop_clock_alpha(&shim) == (double)native.accumulator / ((double)1000000000 * (double)OS_VI_NTSC_HZ_DEN));
    printf("tick equivalence: %llu advances, %llu ticks, %llu ns dropped, all identical\n", (unsigned long long)compared,
           (unsigned long long)total_steps, (unsigned long long)dropped);
    return 0;
}
