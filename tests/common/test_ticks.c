/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "../test_check.h"
#include <stdint.h>

int main(void) {
    Com_TickClock clock;
    Test_Check(!Com_TickInit(&clock, 0) && !Com_TickInit(&clock, 1001), "tick rate bounds");
    Test_Check(Com_TickInit(&clock, 60), "60 Hz clock");
    Com_TickResult result = Com_TickAdvance(&clock, 16666666, 8);
    Test_Check(result.steps == 0 && result.alpha > 0.99 && result.alpha < 1,
               "sub-tick duration retained");
    result = Com_TickAdvance(&clock, 1, 8);
    Test_Check(result.steps == 1 && result.alpha < 0.000001 && clock.ticks == 1,
               "rational tick boundary");
    (void)Com_TickInit(&clock, 60);
    for (int i = 0; i < 100; ++i)
        (void)Com_TickAdvance(&clock, 10000000, 8);
    Test_Check(clock.ticks == 60 && clock.accumulator == 0,
               "one second has exactly 60 ticks without rounding drift");
    (void)Com_TickInit(&clock, 100);
    result = Com_TickAdvance(&clock, 25000000, 8);
    Test_Check(result.steps == 2 && result.alpha == 0.5, "multiple steps and interpolation");
    result = Com_TickAdvance(&clock, 0, 8);
    Test_Check(result.steps == 0 && result.alpha == 0.5, "render-only frame");
    result = Com_TickAdvance(&clock, 1000000000, 8);
    Test_Check(result.steps == 8 && result.dropped_ns == 920000000 && result.alpha == 0.5,
               "stall clamp and step budget preserve fractional time");
    result = Com_TickAdvance(&clock, UINT64_MAX, 8);
    Test_Check(result.steps == 8 && result.alpha >= 0 && result.alpha < 1,
               "huge duration does not overflow");
    (void)Com_TickInit(&clock, 60);
    result = Com_TickAdvance(&clock, 20000000, 0);
    Test_Check(result.steps == 0 && result.dropped_ns > 0 && result.alpha > 0,
               "zero budget drops whole steps");
    Test_Check(!Com_TickInitRational(&clock, 0, 1001) && !Com_TickInitRational(&clock, 60000, 0) &&
                   !Com_TickInitRational(&clock, 60000001, 1001) && !Com_TickInitRational(&clock, 60000, 1000001),
               "rational tick rate bounds");
    Test_Check(Com_TickInitRational(&clock, 60000, 1001) && clock.rate == 60,
               "rational 60000/1001 Hz clock");
    /* 1001 seconds split into 10 ms slices must yield exactly 60000 ticks with zero drift. */
    for (int i = 0; i < 100100; ++i)
        (void)Com_TickAdvance(&clock, 10000000, 8);
    Test_Check(clock.ticks == 60000 && clock.accumulator == 0,
               "rational clock accumulates zero drift over 1001 seconds");
    /* Fast 2 ms render deltas never accelerate rational simulation ticks. */
    Test_Check(Com_TickInitRational(&clock, 60000, 1001), "reset rational clock");
    for (int i = 0; i < 5005; ++i)
        (void)Com_TickAdvance(&clock, 2000000, 8);
    Test_Check(clock.ticks == 600 && clock.accumulator == 0,
               "2 ms render steps lock to exact 60000/1001 Hz over 10.01 seconds");
    Com_TickReset(&clock);
    Test_Check(clock.accumulator == 0 && clock.ticks == 600, "reset clears fractional accumulator only");
    return 0;
}
