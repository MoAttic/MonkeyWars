/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seven point framerate matrix: 15, 30, 50, 60, 77, 120 and 2000 pictures a second, each driven on exact wall time
 * through the loop's tick clock (boot/loop_clock.h), the slot clock (boot/pacing.h), the interpolation alpha and the wall
 * clock audio stream (audio/snd_dma.h with audio/tick_debt.h). Every rate is held to one list of facts:
 *  - tick cadence: after any pass the ticks stepped and the accumulator are exactly what the wall time owes, so 1001 s
 *    hold exactly 60000 ticks at every rate, with no drift, no speedup and no dropped time;
 *  - alpha: the clock's fraction and the interpolation alpha stay in range and never go down inside a game frame, and
 *    follow the wall time exactly;
 *  - smoothness: the continuous simulation time moves the same distance on every pass of a rate, 77 Hz included, so a
 *    rate that is not a divisor of the tick rate shows no beat;
 *  - precision: 500 us passes at 2000 Hz and single nanosecond passes lose nothing;
 *  - catch up: 15 Hz passes owe three or four ticks inside the step budget, and a stall clamps once and recovers;
 *  - slots: n slots are exactly n periods from the first, with no truncation drift;
 *  - audio: the stream follows the ticks to the frame with no underrun and no overflow. */
#include "../../code/audio/sample_clock.h"
#include "../../code/audio/snd_dma.h"
#include "../../code/audio/tick_debt.h"
#include "../boot/loop_clock.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            if (fails < 40) fprintf(stderr, "FAIL %s:%d %s (rate %u)\n", __FILE__, __LINE__, #c, cur_hz);              \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const uint32_t RATES[] = {15, 30, 50, 60, 77, 120, 2000};
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
static uint32_t cur_hz;
static const uint64_t NS = 1000000000u;
enum { WINDOW_S = 1001 };

/* The wall time of pass k of a presenter that holds hz exactly: floor(k * 1e9 / hz). */
static uint64_t pass_ns(uint64_t k, uint32_t hz)
{
    return (uint64_t)((unsigned __int128)k * NS / hz);
}

/* What the wall time owes: whole ticks and the accumulator, from 128 bit arithmetic. */
static uint64_t owed_ticks(uint64_t t_ns)
{
    return (uint64_t)((unsigned __int128)t_ns * OS_VI_NTSC_HZ_NUM / n64c_sim_clock_unit());
}
static uint64_t owed_accumulator(uint64_t t_ns)
{
    return (uint64_t)((unsigned __int128)t_ns * OS_VI_NTSC_HZ_NUM % n64c_sim_clock_unit());
}

/* Tick cadence, alpha and smoothness over 1001 s of one rate. lead_slots is how many pictures ahead of the last tick the
 * alpha is evaluated (0: at the pass, 1: a picture later, as a vsync swap shows it). */
static void run_rate(uint32_t hz, uint32_t game_period, unsigned lead_slots)
{
    N64cLoopClock clock;
    const uint64_t passes = (uint64_t)WINDOW_S * hz;
    const double lead_vis = n64c_lead_vis((uint64_t)lead_slots * (NS / hz), 1);
    double prior_time = -1.0, delta_min = 1e9, delta_max = -1e9, prior_alpha = 0.0;
    uint64_t prior_commit = 0;
    uint32_t max_steps = 0, zero_steps = 0;
    float alpha_min = 2.0f;
    n64c_loop_clock_init(&clock, 1, 0);
    for (uint64_t k = 1; k <= passes; ++k) {
        const uint64_t t = pass_ns(k, hz);
        const N64cLoopStep step = n64c_loop_clock_advance(&clock, t, NATIVE_SIM_MAX_STEPS_DEFAULT);
        CHECK(step.dropped_ns == 0);
        CHECK(clock.tick.ticks == owed_ticks(t));
        CHECK(clock.tick.accumulator == owed_accumulator(t));
        CHECK(step.alpha >= 0.0 && step.alpha < 1.0);
        if (step.steps > max_steps) max_steps = step.steps;
        zero_steps += step.steps == 0;
        const double time = (double)clock.tick.ticks + step.alpha;
        if (prior_time >= 0.0) {
            const double delta = time - prior_time;
            CHECK(delta > 0.0);
            if (delta < delta_min) delta_min = delta;
            if (delta > delta_max) delta_max = delta;
        }
        const uint64_t commit = (clock.tick.ticks / game_period) * game_period;
        const float alpha = n64c_sim_interp_alpha(clock.tick.ticks, step.alpha, commit, game_period, lead_vis);
        CHECK(alpha >= 0.0f && alpha <= 1.0f);
        if (prior_time >= 0.0 && commit == prior_commit) CHECK(alpha >= prior_alpha);
        /* The alpha follows the wall time to float precision. */
        const double want = (time + lead_vis - (double)commit) / (double)game_period;
        const double clamped = want < 0.0 ? 0.0 : want > 1.0 ? 1.0 : want;
        CHECK(alpha - clamped < 3e-7 && clamped - alpha < 3e-7);
        if (prior_time >= 0.0 && commit == prior_commit && alpha > 0.0f && alpha < 1.0f && prior_alpha > 0.0f &&
            prior_alpha < 1.0f) {
            const double got = alpha - prior_alpha, expect = (time - prior_time) / (double)game_period;
            CHECK(got - expect < 4e-7 && expect - got < 4e-7);
        }
        if (alpha < alpha_min) alpha_min = alpha;
        prior_time = time;
        prior_alpha = alpha;
        prior_commit = commit;
    }
    CHECK(clock.tick.ticks == 60000u && clock.tick.accumulator == 0);
    /* The continuous time moves the same distance each pass: the spread is the one nanosecond the pass times round to. */
    CHECK(delta_max - delta_min < 2e-7);
    /* Below the tick rate every pass owes a tick or more, above it some passes owe none. */
    if (hz < 60) CHECK(zero_steps == 0);
    if (hz > 60) CHECK(zero_steps > 0 && max_steps <= 1);
    if (hz == 15) CHECK(max_steps == 4);
    printf("rate %4u period %u lead %u: %" PRIu64 " passes, ticks %" PRIu64 ", max steps %u, zero-step passes %u, "
           "time delta spread %.2e\n",
           hz, game_period, lead_slots, passes, clock.tick.ticks, max_steps, zero_steps, delta_max - delta_min);
}

/* Passes of 1 ns and 500 us hold the accumulator exactly: nothing rounds away however small the delta. */
static void micro_dt(void)
{
    static const uint64_t dts[] = {1, 7, 1000, 500000};
    for (size_t i = 0; i < COUNT(dts); ++i) {
        N64cLoopClock clock;
        n64c_loop_clock_init(&clock, 1, 0);
        uint64_t t = 0;
        const uint64_t passes = dts[i] < 1000 ? 2000000u : 200000u;
        for (uint64_t k = 0; k < passes; ++k) {
            t += dts[i];
            const N64cLoopStep step = n64c_loop_clock_advance(&clock, t, NATIVE_SIM_MAX_STEPS_DEFAULT);
            CHECK(step.dropped_ns == 0 && step.steps <= 1);
        }
        CHECK(clock.tick.ticks == owed_ticks(t));
        CHECK(clock.tick.accumulator == owed_accumulator(t));
    }
}

/* 15 Hz owes several ticks a pass and stays inside the step budget. A one second stall clamps to 250 ms, once, and the
 * passes after it are the same as before: the loop does not spiral and does not run fast to make the time up. */
static void catch_up_15(void)
{
    N64cLoopClock clock;
    uint64_t dropped = 0, t = 0, late = 0;
    uint32_t after_stall_max = 0;
    cur_hz = 15;
    n64c_loop_clock_init(&clock, 1, 0);
    for (uint64_t k = 1; k <= 15u * 60u; ++k) {
        if (k == 15u * 30u) late = NS; /* the stall: this pass and every one after land a second late */
        t = pass_ns(k, 15) + late;
        const N64cLoopStep step = n64c_loop_clock_advance(&clock, t, NATIVE_SIM_MAX_STEPS_DEFAULT);
        dropped += step.dropped_ns;
        CHECK(step.steps >= 3 && step.steps <= (k == 15u * 30u ? 8u : 4u));
        CHECK(clock.tick.ticks <= owed_ticks(t));
        if (k > 15u * 30u + 1u && step.steps > after_stall_max) after_stall_max = step.steps;
    }
    CHECK(after_stall_max <= 4);
    /* One stall of 1 s + 66 ms: all but 250 ms is dropped, and the dropped time plus the ticks run is what the wall owes. */
    CHECK(dropped > 0);
    const uint64_t lost_ticks = (uint64_t)((unsigned __int128)dropped * OS_VI_NTSC_HZ_NUM / n64c_sim_clock_unit());
    CHECK(clock.tick.ticks + lost_ticks <= owed_ticks(t));
    CHECK(clock.tick.ticks + lost_ticks + 2 >= owed_ticks(t));
}

/* n slots are exactly n periods from the first, at every rate and for both slot shapes. */
static void slots_do_not_drift(void)
{
    for (size_t i = 0; i < COUNT(RATES); ++i) {
        N64cSlotPlan plan = {0};
        uint64_t frac = 0;
        long long slot = 0;
        cur_hz = RATES[i];
        const int planned = n64c_slot_plan(RATES[i], 1, &plan);
        CHECK(planned);
        const uint64_t n = (uint64_t)WINDOW_S * RATES[i];
        for (uint64_t k = 1; k <= n; ++k) {
            const long long next = n64c_slot_next(&plan, slot, &frac);
            CHECK(next > slot && (uint64_t)(next - slot) >= (uint64_t)plan.period_ns &&
                  (uint64_t)(next - slot) <= (uint64_t)plan.period_ns + 1u);
            slot = next;
            const uint64_t want = (uint64_t)((unsigned __int128)k * plan.period_num / plan.period_den);
            if (k == n || k % 4099u == 0) CHECK((uint64_t)slot == want);
        }
        /* A slot rate that is not a VI multiple ends 1001 s of slots on 1001 s, to within the nanosecond a slot rounds to.
         * A VI multiple (60, 120) keeps the VI's phase, so its slots are the VI's and the exact check above is the one. */
        const long long end = (long long)WINDOW_S * (long long)NS;
        if (!plan.follows_vi) CHECK(slot <= end && slot > end - 2);
    }
}

/* The wall clock audio stream at each rate: the device pulls on its own cadence, each tick queues what the sample clock
 * owes, and the stream ends 60 s on with the exact frame total, no underrun and no overflow. */
enum { RATE = 32000, CALLBACK_FRAMES = 512, MAX_PRODUCE = S_MAX_RATE / S_GUEST_VI_HZ + 1 };
typedef struct {
    S_PcmRing ring;
    S_TickDebt debt;
    N64cLoopClock loop;
    uint64_t next_callback_ns, produced;
    int16_t pcm[MAX_PRODUCE * (S_TICK_DEBT_MAX + 1) * 2];
    int16_t out[CALLBACK_FRAMES * 2];
} Rig;

static void rig_run(Rig *rig, uint32_t hz, uint64_t from_k, uint64_t to_k)
{
    for (uint64_t k = from_k; k <= to_k; ++k) {
        const uint64_t t = pass_ns(k, hz);
        while (rig->next_callback_ns <= t) {
            S_PaintPcm(&rig->ring, rig->out, CALLBACK_FRAMES, RATE);
            rig->next_callback_ns += (uint64_t)CALLBACK_FRAMES * NS / RATE;
        }
        const N64cLoopStep step = n64c_loop_clock_advance(&rig->loop, t, NATIVE_SIM_MAX_STEPS_DEFAULT);
        S_TickDebtOweNs(&rig->debt, step.dropped_ns, OS_VI_NTSC_HZ_NUM, OS_VI_NTSC_HZ_DEN);
        for (uint32_t s = 0; s < step.steps; ++s) {
            const uint64_t frames = S_TickDebtTake(&rig->debt, RATE, N64C_GUEST_VI_HZ, 1);
            CHECK(frames <= MAX_PRODUCE);
            S_QueuePcm(&rig->ring, rig->pcm, (size_t)frames, RATE);
            rig->produced += frames;
        }
    }
}

static void audio_at(uint32_t hz)
{
    static Rig rig;
    cur_hz = hz;
    memset(&rig, 0, sizeof rig);
    S_EnableClockSync(&rig.ring, n64c_audio_nominal_ratio());
    n64c_loop_clock_init(&rig.loop, 1, 0);
    rig.next_callback_ns = (uint64_t)CALLBACK_FRAMES * NS / RATE;
    rig_run(&rig, hz, 1, 5u * hz);
    CHECK(rig.ring.state == S_PLAY);
    rig.ring.underruns = 0;
    rig.ring.overflows = 0;
    rig_run(&rig, hz, 5u * hz + 1, 65u * hz);
    CHECK(rig.ring.underruns == 0);
    CHECK(rig.ring.overflows == 0);
    CHECK(rig.ring.state == S_PLAY);
    CHECK(rig.ring.queued <= S_CapacityFrames(RATE));
    CHECK(rig.produced == rig.loop.tick.ticks * RATE / N64C_GUEST_VI_HZ);
    printf("rate %4u audio: %" PRIu64 " ticks, %" PRIu64 " frames, underruns %" PRIu64 ", overflows %" PRIu64 "\n", hz,
           rig.loop.tick.ticks, rig.produced, (uint64_t)rig.ring.underruns, (uint64_t)rig.ring.overflows);
}

int main(void)
{
    static const uint32_t periods[] = {1, 2, 4};
    for (size_t i = 0; i < COUNT(RATES); ++i) {
        cur_hz = RATES[i];
        for (size_t p = 0; p < COUNT(periods); ++p)
            for (unsigned lead = 0; lead < 2; ++lead) run_rate(RATES[i], periods[p], lead);
    }
    micro_dt();
    catch_up_15();
    slots_do_not_drift();
    for (size_t i = 0; i < COUNT(RATES); ++i) audio_at(RATES[i]);
    if (fails) {
        fprintf(stderr, "%d failures\n", fails);
        return 1;
    }
    puts("fps matrix test passed");
    return 0;
}
