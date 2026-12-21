/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's simulation clock (shim/boot/pacing.h) for the whoosh pacing test. Its own unit, because the shim's
   OS header and the game headers declare the same libultra names differently. */
#include <stdint.h>

#include "loop_clock.h"
#include "whoosh_pacing.h"

static N64cLoopClock clock;
static uint64_t now, period, stall;
static unsigned pictures;

void WhooshPacing_Start(unsigned hz, unsigned long long stall_ns) {
    now = 0;
    period = 1000000000ull / hz;
    stall = stall_ns;
    pictures = 0;
    n64c_loop_clock_init(&clock, 1, now);
}

unsigned WhooshPacing_NextPicture(void) {
    now += period + (pictures == 3 ? stall : 0);
    ++pictures;
    return n64c_loop_clock_advance(&clock, now, NATIVE_SIM_MAX_STEPS_DEFAULT).steps;
}
