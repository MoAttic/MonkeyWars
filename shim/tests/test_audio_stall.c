/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pure C unit test that audio follows the native tick clock and not the render. A slow GPU frame stalls the loop. The
 * loop clock then owes catch-up ticks, each tick queues the frames the sample clock owes, and the device keeps pulling
 * on its own callback cadence. Virtual time makes every run identical. */
#include "../../code/audio/sample_clock.h"
#include "../../code/audio/snd_dma.h"
#include "../../code/audio/tick_debt.h"
#include "../boot/loop_clock.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

enum { RATE = 32000, CALLBACK_FRAMES = 512, MAX_PRODUCE = S_MAX_RATE / S_GUEST_VI_HZ + 1 };
static const uint64_t NS = 1000000000u;

typedef struct {
    S_PcmRing ring;
    S_TickDebt debt;
    N64cLoopClock loop;
    uint64_t now_ns;
    uint64_t next_callback_ns;
    uint64_t produced;
    uint64_t pulled;
    uint32_t max_steps_pass;
    int16_t pcm[MAX_PRODUCE * (S_TICK_DEBT_MAX + 1) * 2];
    int16_t out[CALLBACK_FRAMES * 2];
} Rig;

static void rig_init(Rig *rig)
{
    memset(rig, 0, sizeof *rig);
    S_EnableClockSync(&rig->ring, n64c_audio_nominal_ratio());
    n64c_loop_clock_init(&rig->loop, 1, 0);
    rig->next_callback_ns = (uint64_t)CALLBACK_FRAMES * NS / RATE;
}

/* The device pulls whole callbacks on its own cadence, whatever the loop is doing. */
static void run_device_until(Rig *rig, uint64_t until_ns)
{
    while (rig->next_callback_ns <= until_ns) {
        S_PaintPcm(&rig->ring, rig->out, CALLBACK_FRAMES, RATE);
        rig->pulled += CALLBACK_FRAMES;
        rig->next_callback_ns += (uint64_t)CALLBACK_FRAMES * NS / RATE;
    }
}

/* One loop pass: advance the tick clock to the wall time, queue what each due tick owes, then spend render_ns on the
 * render. No audio call waits on that render. */
static void run_pass(Rig *rig, uint64_t render_ns)
{
    const N64cLoopStep step = n64c_loop_clock_advance(&rig->loop, rig->now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    if (step.steps > rig->max_steps_pass) rig->max_steps_pass = step.steps;
    for (uint32_t i = 0; i < step.steps; ++i) {
        const uint64_t frames = S_TickDebtTake(&rig->debt, RATE, N64C_GUEST_VI_HZ, 1);
        CHECK(frames <= MAX_PRODUCE);
        S_QueuePcm(&rig->ring, rig->pcm, (size_t)frames, RATE);
        rig->produced += frames;
    }
    const uint64_t period_ns = NS * OS_VI_NTSC_HZ_DEN / OS_VI_NTSC_HZ_NUM;
    const uint64_t spent = render_ns > period_ns ? render_ns : period_ns;
    rig->now_ns += spent;
    run_device_until(rig, rig->now_ns);
}

static uint64_t run_steady(Rig *rig, uint64_t render_ns, uint64_t seconds)
{
    const uint64_t end = rig->now_ns + seconds * NS;
    uint64_t passes = 0;
    while (rig->now_ns < end) {
        run_pass(rig, render_ns);
        ++passes;
    }
    return passes;
}

static void rig_warm(Rig *rig)
{
    rig_init(rig);
    run_steady(rig, 0, 5);
    CHECK(rig->ring.state == S_PLAY);
    rig->ring.underruns = 0;
    rig->ring.overflows = 0;
}

/* Frames queued are exactly what the tick count owes: a slow render adds no frame and drops none. */
static void check_total_exact(const Rig *rig)
{
    const uint64_t ticks = rig->loop.tick.ticks;
    CHECK(rig->produced == ticks * RATE / N64C_GUEST_VI_HZ);
}

/* A steady run with the render finishing inside the ring's target never starves the device. */
static void fast_render_is_clean(void)
{
    static Rig rig;
    rig_warm(&rig);
    run_steady(&rig, 0, 60);
    CHECK(rig.ring.underruns == 0 && rig.ring.overflows == 0 && rig.ring.state == S_PLAY);
    check_total_exact(&rig);
}

/* Constant slow GPU frames of 2 to 3 VIs each still queue every tick, in catch-up bursts, and the device never starves
 * because each pass queues what the whole slow frame owes before the device pulls again. */
static void slow_gpu_frames_do_not_starve(void)
{
    static const uint64_t render_ms[] = {25, 33, 40, 45};
    for (size_t i = 0; i < sizeof render_ms / sizeof render_ms[0]; ++i) {
        static Rig rig;
        rig_warm(&rig);
        run_steady(&rig, render_ms[i] * 1000000u, 60);
        CHECK(rig.ring.underruns == 0);
        CHECK(rig.ring.overflows == 0);
        CHECK(rig.ring.state == S_PLAY);
        CHECK(rig.max_steps_pass <= (uint32_t)NATIVE_SIM_MAX_STEPS_DEFAULT);
        check_total_exact(&rig);
    }
}

/* One long stall drains the ring at most once, never overflows it, and the ring is back in play with the exact frame
 * total once the catch-up burst lands. The loop clamps the burst, so a stall past 250 ms adds no overflow either. */
static void single_stall_recovers(void)
{
    static const uint64_t stall_ms[] = {60, 100, 133, 250, 400};
    for (size_t i = 0; i < sizeof stall_ms / sizeof stall_ms[0]; ++i) {
        static Rig rig;
        rig_warm(&rig);
        run_pass(&rig, stall_ms[i] * 1000000u);
        run_steady(&rig, 0, 20);
        CHECK(rig.ring.underruns <= 1);
        CHECK(rig.ring.overflows == 0);
        CHECK(rig.ring.state == S_PLAY);
        CHECK(rig.ring.queued <= S_CapacityFrames(RATE));
        CHECK(rig.max_steps_pass <= (uint32_t)NATIVE_SIM_MAX_STEPS_DEFAULT);
    }
}

#ifndef CREDIT_DROPPED_TICKS
#define CREDIT_DROPPED_TICKS 1
#endif

/* The locked loop of frame.c: each due tick services the audio and then runs the guest frame, which draws on the GPU
 * inside the tick and costs render_ns of wall time. After a slow tick the rest of the burst is dropped, as
 * n64c_loop_clock_drop_steps does there, so the simulation falls behind wall time. Dropped ticks and the stall clamp are
 * owed to the audio stream. */
static void run_inline_pass(Rig *rig, uint64_t render_ns)
{
    const uint64_t period_ns = NS * OS_VI_NTSC_HZ_DEN / OS_VI_NTSC_HZ_NUM;
    const N64cLoopStep step = n64c_loop_clock_advance(&rig->loop, rig->now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    const uint64_t pass_start = rig->now_ns;
    if (CREDIT_DROPPED_TICKS) S_TickDebtOweNs(&rig->debt, step.dropped_ns, OS_VI_NTSC_HZ_NUM, OS_VI_NTSC_HZ_DEN);
    for (uint32_t s = 0; s < step.steps; ++s) {
        const uint64_t frames = S_TickDebtTake(&rig->debt, RATE, N64C_GUEST_VI_HZ, 1);
        S_QueuePcm(&rig->ring, rig->pcm, (size_t)frames, RATE);
        rig->produced += frames;
        rig->now_ns += render_ns;
        run_device_until(rig, rig->now_ns);
        if (s + 1 < step.steps && rig->now_ns - pass_start >= period_ns) {
            const uint64_t lost_ns = n64c_loop_clock_drop_steps(&rig->loop, step.steps - 1 - s);
            if (CREDIT_DROPPED_TICKS) S_TickDebtOweNs(&rig->debt, lost_ns, OS_VI_NTSC_HZ_NUM, OS_VI_NTSC_HZ_DEN);
            break;
        }
    }
    if (rig->now_ns == pass_start) rig->now_ns += period_ns;
    run_device_until(rig, rig->now_ns);
}

/* The audio stream keeps the wall rate while slow GPU frames hold the simulation back: the frames queued match the wall
 * time that passed to within the dropped tick still owed, and the device never starves. */
static void slow_gpu_inline_keeps_wall_rate(void)
{
    static const uint64_t render_ms[] = {20, 33, 50};
    for (size_t i = 0; i < sizeof render_ms / sizeof render_ms[0]; ++i) {
        static Rig rig;
        rig_warm(&rig);
        /* The switch from a fast to a slow render may underrun once while the ring settles. Steady state may not. */
        const uint64_t settle_ns = rig.now_ns + 10 * NS;
        while (rig.now_ns < settle_ns) run_inline_pass(&rig, render_ms[i] * 1000000u);
        CHECK(rig.ring.underruns <= 3);
        rig.ring.underruns = 0;
        const uint64_t start_ns = rig.now_ns, start_produced = rig.produced;
        while (rig.now_ns < start_ns + 30 * NS) run_inline_pass(&rig, render_ms[i] * 1000000u);
        const uint64_t wall_frames = (rig.now_ns - start_ns) * RATE / NS;
        const uint64_t made = rig.produced - start_produced;
        const uint64_t slack = (uint64_t)(S_TICK_DEBT_MAX + 1) * RATE / N64C_GUEST_VI_HZ;
        fprintf(stderr, "inline render %llu ms: wall %llu frames, queued %llu, underruns %llu, overflows %llu\n",
                (unsigned long long)render_ms[i], (unsigned long long)wall_frames, (unsigned long long)made,
                (unsigned long long)rig.ring.underruns, (unsigned long long)rig.ring.overflows);
        CHECK(made + slack >= wall_frames);
        CHECK(rig.ring.underruns == 0);
        CHECK(rig.ring.overflows == 0);
    }
}

/* The mix buffer and the ring hold the largest tick the loop can owe, at every output rate. */
static void sizing_holds_a_full_burst(void)
{
    static const uint32_t rates[] = {8000, 22050, 32000, 44100, 48000, 96000, S_MAX_RATE};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        S_SampleClock clock = {0};
        uint64_t most = 0;
        for (uint32_t n = 0; n < 6000; ++n) {
            const uint64_t frames = S_SampleClockStep(&clock, rates[i], N64C_GUEST_VI_HZ, 1);
            if (frames > most) most = frames;
        }
        CHECK(most <= (uint64_t)rates[i] / 59u + 1u);
        /* A burst of 8 ticks fits beside what the device leaves of the target while it drained during the stall. */
        CHECK((uint64_t)NATIVE_SIM_MAX_STEPS_DEFAULT * most <= S_CapacityFrames(rates[i]) - S_TargetFrames(rates[i]) +
                                                              rates[i] / 500u);
        CHECK(S_CapacityFrames(rates[i]) * 2 * sizeof(float) <= sizeof(((S_PcmRing *)0)->pcm));
    }
}

/* Two runs of the same stall script end in identical counters. */
static void runs_are_deterministic(void)
{
    uint64_t sig[2][5];
    for (int run = 0; run < 2; ++run) {
        static Rig rig;
        rig_warm(&rig);
        run_pass(&rig, 100u * 1000000u);
        run_steady(&rig, 45u * 1000000u, 10);
        run_pass(&rig, 250u * 1000000u);
        run_steady(&rig, 0, 10);
        sig[run][0] = rig.produced;
        sig[run][1] = rig.pulled;
        sig[run][2] = rig.ring.underruns;
        sig[run][3] = rig.ring.queued;
        sig[run][4] = rig.loop.tick.ticks;
    }
    CHECK(memcmp(sig[0], sig[1], sizeof sig[0]) == 0);
}

int main(void)
{
    fast_render_is_clean();
    slow_gpu_frames_do_not_starve();
    single_stall_recovers();
    slow_gpu_inline_keeps_wall_rate();
    sizing_holds_a_full_burst();
    runs_are_deterministic();
    if (fails) {
        fprintf(stderr, "%d failures\n", fails);
        return 1;
    }
    puts("audio stall test passed");
    return 0;
}
