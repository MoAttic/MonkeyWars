/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Audio owed for simulation time the loop dropped. A slow render makes the loop drop ticks (a yielded burst, a stall
 * clamp), and the simulation then runs behind wall time. The audio stream must not: each dropped nanosecond is still owed
 * its frames, so the PCM ring is fed at the wall rate and a slow GPU frame never starves or shortens the audio. The frames
 * ride the next serviced tick, and a block the worker queue could not take is kept and sent with the next one. */
#ifndef SND_TICK_DEBT_H
#define SND_TICK_DEBT_H

#include "sample_clock.h"

#include <stdint.h>

/* The most dropped ticks one block carries: what the PCM ring can take on top of its setpoint. */
enum { S_TICK_DEBT_MAX = 16 };

typedef struct {
    S_SampleClock clock;
    uint64_t owed_ticks;    /* whole ticks of dropped time, not yet turned into frames */
    uint64_t carry_units;   /* the part of a tick still owed, in wall ns times tick_num */
    uint64_t unsent_frames; /* frames made for a block the worker queue could not take */
} S_TickDebt;

/* The loop dropped `ns` of wall time at the loop's tick rate tick_num / tick_den. */
static inline void S_TickDebtOweNs(S_TickDebt *debt, uint64_t ns, uint32_t tick_num, uint32_t tick_den)
{
    if (!tick_num || !tick_den) return;
    const uint64_t tick_units = 1000000000ull * tick_den;
    const uint64_t units = debt->carry_units + ns * tick_num;
    debt->carry_units = units % tick_units;
    debt->owed_ticks += units / tick_units;
    if (debt->owed_ticks > S_TICK_DEBT_MAX) debt->owed_ticks = S_TICK_DEBT_MAX;
}

/* Frames for one serviced tick: its own, the whole ticks owed for dropped time, and any block that was not sent. The
 * audio rate arguments are the sample clock's tick ratio (sample_clock.h). */
static inline uint64_t S_TickDebtTake(S_TickDebt *debt, uint32_t rate, uint32_t tick_num, uint32_t tick_den)
{
    const uint64_t ticks = 1 + debt->owed_ticks;
    debt->owed_ticks = 0;
    const uint64_t frames = debt->unsent_frames + S_SampleClockAdvance(&debt->clock, ticks, rate, tick_num, tick_den);
    debt->unsent_frames = 0;
    return frames;
}

/* The block of `frames` could not be queued: keep it for the next tick. */
static inline void S_TickDebtUnsent(S_TickDebt *debt, uint64_t frames) { debt->unsent_frames = frames; }
#endif
