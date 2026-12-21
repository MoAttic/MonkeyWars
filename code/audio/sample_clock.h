/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native audio sample clock: how many audio frames one simulation tick owes, as exact integer arithmetic.
 *
 * Audio follows simulation time, not the VI. The tick rate is a ratio (60/1, 60000/1001) that the caller passes in, so
 * this clock holds no VI constant and no wall time. After n ticks the frames handed out are exactly
 * floor(n * rate * den / num) whatever the batching of the calls, so the stream never drifts from the tick count and a
 * stall or a catch-up burst of ticks queues the same total as steady stepping. At 60/1 it hands out the same frames per
 * tick as the old per-VI accumulator did. */
#ifndef SND_SAMPLE_CLOCK_H
#define SND_SAMPLE_CLOCK_H

#include <stdint.h>

typedef struct {
    uint64_t remainder; /* in units of 1/tick_num frame: always below tick_num after a step */
} S_SampleClock;

/* Frames for `ticks` simulation ticks of `tick_num / tick_den` ticks a second at `rate` frames a second. A zero ratio
 * part or a zero rate owes nothing and leaves the clock alone. */
static inline uint64_t S_SampleClockAdvance(S_SampleClock *clock, uint64_t ticks, uint32_t rate, uint32_t tick_num,
                                            uint32_t tick_den)
{
    if (!rate || !tick_num || !tick_den) return 0;
    const uint64_t add = ticks * (uint64_t)rate * tick_den;
    const uint64_t total = clock->remainder + add;
    clock->remainder = total % tick_num;
    return total / tick_num;
}

static inline uint64_t S_SampleClockStep(S_SampleClock *clock, uint32_t rate, uint32_t tick_num, uint32_t tick_den)
{
    return S_SampleClockAdvance(clock, 1, rate, tick_num, tick_den);
}
#endif
