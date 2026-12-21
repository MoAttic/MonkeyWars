/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's tick clock: the native fixed tick clock (qcommon Com_TickClock, run by com_tick_core.h) at the NTSC VI
 * rate times the run's speed, with the loop's own policy around it: anchoring to a monotonic wall time, speed 0 for an
 * uncapped run with no wall pacing, a primed first tick, and dropping unrun ticks of a burst. Display refresh rates, fast
 * vsync swaps and triple-buffered swaps never re-anchor or advance this clock faster than 1.0x. The arithmetic is the
 * native simulation's (tests/shim test_tick_equivalence holds the two bit identical), not a copy of it. */
#ifndef NATIVE_BOOT_LOOP_CLOCK_H
#define NATIVE_BOOT_LOOP_CLOCK_H
#include "pacing.h"
#include "../../code/qcommon/com_tick_core.h"

typedef struct {
    Com_TickClock tick;   /* the native clock: accumulator in units of 1 / (1e9 * OS_VI_NTSC_HZ_DEN), ticks stepped */
    uint64_t last_ns;     /* last monotonic wall timestamp observed */
    uint32_t speed;       /* wall-clock speed multiplier (1 = real time, 0 = uncapped/no wall pacing) */
    int started;          /* 1 once anchored to a monotonic wall timestamp */
} N64cLoopClock;

typedef struct {
    uint32_t steps;       /* whole ticks due on this pass (0..max_steps) */
    double alpha;         /* fractional progress [0, 1) toward the next tick */
    uint64_t elapsed_ns;  /* clamped wall elapsed nanoseconds applied to the accumulator */
    uint64_t dropped_ns;  /* wall nanoseconds clamped by the stall clamp or the step budget */
} N64cLoopStep;

/* The native clock at the VI rate times speed. Ticks stepped are kept, the accumulator starts empty. Speed 0 holds no
 * rate: the loop does not pace by wall time then. */
static inline void native_loop_clock_set_speed(N64cLoopClock *clock,uint32_t speed)
{
    const uint64_t ticks=clock->tick.ticks;
    clock->speed=speed;
    if (!speed || !Com_TickInitRationalCore(&clock->tick,OS_VI_NTSC_HZ_NUM*speed,OS_VI_NTSC_HZ_DEN))
        clock->tick=(Com_TickClock){0};
    clock->tick.ticks=ticks;
}

static inline void native_loop_clock_reset(N64cLoopClock *clock,uint32_t speed,uint64_t now_ns)
{
    native_loop_clock_set_speed(clock,speed);
    clock->last_ns=now_ns;
    clock->started=1;
}

static inline void n64c_loop_clock_init(N64cLoopClock *clock,uint32_t speed,uint64_t now_ns)
{
    *clock=(N64cLoopClock){0};
    native_loop_clock_reset(clock,speed,now_ns);
}

/* Prime the accumulator with one ready tick so start or resume runs the first tick immediately. */
static inline void n64c_loop_clock_prime(N64cLoopClock *clock)
{
    if (clock->speed) clock->tick.accumulator=n64c_sim_clock_unit();
}

static inline double n64c_loop_clock_alpha(const N64cLoopClock *clock)
{
    if (!clock->speed) return 0.0;
    return (double)clock->tick.accumulator/(double)n64c_sim_clock_unit();
}

/* Advance the clock to monotonic wall time now_ns, returning 0..max_steps whole ticks due and the fractional remainder
 * alpha in [0, 1). Backwards timestamps clamp to 0; stalls clamp to 250 ms. */
static inline N64cLoopStep n64c_loop_clock_advance(N64cLoopClock *clock,uint64_t now_ns,uint32_t max_steps)
{
    N64cLoopStep out={0};
    if (!clock->started) {
        clock->last_ns=now_ns;
        clock->started=1;
    }
    const uint64_t delta=now_ns>clock->last_ns ? now_ns-clock->last_ns : 0;
    clock->last_ns=now_ns;
    if (!clock->speed) {
        out.steps=max_steps ? 1u : 0u;
        out.elapsed_ns=delta;
        clock->tick.ticks+=out.steps;
        return out;
    }
    const Com_TickResult due=Com_TickAdvanceCore(&clock->tick,delta,max_steps);
    out.steps=due.steps;
    out.alpha=due.alpha;
    out.dropped_ns=due.dropped_ns;
    out.elapsed_ns=delta>N64C_SIM_MAX_ELAPSED_NS ? N64C_SIM_MAX_ELAPSED_NS : delta;
    return out;
}

/* Wall nanoseconds remaining until the next tick is due (0 when uncapped or a tick is already ready). */
static inline uint64_t n64c_loop_clock_next_ns(const N64cLoopClock *clock)
{
    if (!clock->speed) return 0;
    const uint64_t unit=n64c_sim_clock_unit();
    if (clock->tick.accumulator>=unit) return 0;
    const uint64_t rate_num=clock->tick.rate_num;
    const uint64_t rem=unit-clock->tick.accumulator;
    return (rem+rate_num-1)/rate_num;
}

/* Drop unrun catch-up ticks from a burst (e.g. when a slow non-deferred GPU render already exceeded one VI in unlocked
 * mode), keeping the tick count equal to the ticks actually simulated and discarding excess backlog so presentation
 * never starves behind multiple unpresented GPU frames. */
/* Returns the wall nanoseconds of simulation time the drop discards (the unrun ticks and the partial tick in the
 * accumulator), so the audio stream can still be fed for them. */
static inline uint64_t n64c_loop_clock_drop_steps(N64cLoopClock *clock,uint32_t unrun)
{
    if (!unrun || !clock->speed) return 0;
    if (unrun>clock->tick.ticks) unrun=(uint32_t)clock->tick.ticks;
    const uint64_t lost=(unrun*n64c_sim_clock_unit()+clock->tick.accumulator)/clock->tick.rate_num;
    clock->tick.ticks-=unrun;
    clock->tick.accumulator=0;
    return lost;
}
#endif
