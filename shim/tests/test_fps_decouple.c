/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Generic automated test for Quake 3 style fixed-timestep simulation decoupling (boot/pacing.h, audio/snd_dma.h).
 * Verifies across 30, 60, 90, 120, 144, and 240 Hz render rates, variable jittered frame deltas, fast non-blocking
 * and triple-buffered vsync swaps (2 ms and 8.33 ms), and stall recovery that simulation ticks, animation elapsed
 * progress, and audio task/sample cadence remain locked to 1.0x real time (< 0.5% error) while render frames scale
 * smoothly to the target display rate. */
#include "../../code/audio/snd_dma.h"
#include "../boot/loop_clock.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
static unsigned fails;
#define CHECK(c) do { \
    checks++; \
    if (!(c)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
        fails++; \
    } \
} while (0)

enum {
    AUDIO_RATE = 22050,
    AUDIO_BUF_MAX = 2048
};

static const double NTSC_VI_HZ = (double)OS_VI_NTSC_HZ_NUM / (double)OS_VI_NTSC_HZ_DEN;

typedef struct {
    uint64_t sim_ticks;
    uint64_t render_frames;
    uint64_t zero_tick_renders;
    uint64_t multi_tick_renders;
    uint64_t audio_tasks;
    uint64_t audio_samples_produced;
    uint64_t wall_ns;
    double anim_guest_s;
    double max_alpha_jump_error;
    uint64_t audio_overflows;
    uint64_t audio_underruns;
    S_PcmState audio_state;
} DecoupleStats;

typedef uint64_t (*DeltaFn)(void *ctx, uint64_t frame_index);

/* Run a decoupled render+simulation loop for target_wall_ns driven by delta_fn (render frame wall durations),
 * exercising N64cLoopClock, guest animation state, interpolation alpha, and real S_PcmRing audio pacing. */
static DecoupleStats run_decoupled_scenario(const char *name, uint64_t target_wall_ns,
                                            DeltaFn delta_fn, void *delta_ctx,
                                            uint32_t game_period_vis, int check_audio_ring)
{
    N64cLoopClock sim;
    const uint64_t start_ns = 1000000000ull; /* nonzero monotonic epoch */
    n64c_loop_clock_init(&sim, 1, start_ns);

    S_PcmRing ring = {.format = S_PCM_F32};
    S_EnableClockSync(&ring, n64c_audio_nominal_ratio());
    unsigned audio_frac = 0;
    double device_pull_accum = 0.0;
    float pcm_in[AUDIO_BUF_MAX * 2];
    float pcm_out[AUDIO_BUF_MAX * 2];
    for (size_t i = 0; i < AUDIO_BUF_MAX; ++i) {
        pcm_in[2 * i] = 0.25f;
        pcm_in[2 * i + 1] = -0.25f;
    }

    /* Prime the audio ring with S_TARGET_VIS guest VIs (same as startup prefill) when verifying audio continuity. */
    if (check_audio_ring) {
        for (unsigned v = 0; v < S_TARGET_VIS; ++v) {
            audio_frac += AUDIO_RATE;
            const size_t n = audio_frac / N64C_GUEST_VI_HZ;
            audio_frac %= N64C_GUEST_VI_HZ;
            S_QueuePcm(&ring, pcm_in, n, AUDIO_RATE);
        }
    }

    DecoupleStats st = {0};
    uint64_t now_ns = start_ns;
    uint64_t commit_tick = 0;
    double prev_visual_guest_s = 0.0;
    uint64_t frame_idx = 0;

    while (now_ns - start_ns < target_wall_ns) {
        const uint64_t dt_ns = delta_fn(delta_ctx, frame_idx++);
        now_ns += dt_ns;
        const N64cLoopStep step = n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);

        CHECK(step.alpha >= 0.0 && step.alpha < 1.0);
        if (step.steps == 0) st.zero_tick_renders++;
        if (step.steps > 1) st.multi_tick_renders++;

        for (uint32_t s = 0; s < step.steps; ++s) {
            st.sim_ticks++;
            /* Guest simulation advances fixed animation clock by exactly 1/60 guest second per VI. */
            st.anim_guest_s += 1.0 / (double)N64C_GUEST_VI_HZ;
            if (game_period_vis <= 1 || (st.sim_ticks % game_period_vis) == 0) {
                commit_tick = sim.tick.ticks - (step.steps - 1 - s);
            }
            /* One guest audio task per simulation tick (never per render pass). */
            st.audio_tasks++;
            audio_frac += AUDIO_RATE;
            const size_t frames = audio_frac / N64C_GUEST_VI_HZ;
            audio_frac %= N64C_GUEST_VI_HZ;
            st.audio_samples_produced += frames;
            if (check_audio_ring) S_QueuePcm(&ring, pcm_in, frames, AUDIO_RATE);
        }

        /* Host audio device drains continuously on its own wall-clock sample rate, independent of display FPS. */
        if (check_audio_ring) {
            device_pull_accum += (double)dt_ns * (double)AUDIO_RATE / 1e9;
            size_t pull_n = (size_t)device_pull_accum;
            device_pull_accum -= (double)pull_n;
            while (pull_n > 0) {
                const size_t chunk = pull_n > AUDIO_BUF_MAX ? AUDIO_BUF_MAX : pull_n;
                S_PaintPcm(&ring, pcm_out, chunk, AUDIO_RATE);
                pull_n -= chunk;
            }
        }

        /* Interpolated render pass: alpha stays strictly within [0, 1] and continuous visual animation is monotonic. */
        const float alpha = n64c_sim_interp_alpha(sim.tick.ticks, step.alpha, commit_tick, game_period_vis, 0.0);
        CHECK(alpha >= 0.0f && alpha <= 1.0f);
        const double visual_guest_s = ((double)sim.tick.ticks + step.alpha) / (double)N64C_GUEST_VI_HZ;
        CHECK(visual_guest_s + 1e-12 >= prev_visual_guest_s);
        prev_visual_guest_s = visual_guest_s;

        st.render_frames++;
    }

    st.wall_ns = now_ns - start_ns;
    st.audio_overflows = ring.overflows;
    st.audio_underruns = ring.underruns;
    st.audio_state = ring.state;

    const double wall_s = (double)st.wall_ns / 1e9;
    const double actual_sim_hz = (double)st.sim_ticks / wall_s;
    const double actual_render_hz = (double)st.render_frames / wall_s;
    const double sim_err_pct = fabs(actual_sim_hz - NTSC_VI_HZ) / NTSC_VI_HZ * 100.0;
    const double expected_anim_s = wall_s * n64c_audio_nominal_ratio();
    const double anim_err_pct = fabs(st.anim_guest_s - expected_anim_s) / expected_anim_s * 100.0;
    const double expected_audio_samples = wall_s * (double)AUDIO_RATE * n64c_audio_nominal_ratio();
    const double audio_err_pct = fabs((double)st.audio_samples_produced - expected_audio_samples) /
                                 expected_audio_samples * 100.0;

    printf("decouple %-24s wall=%.3fs render=%llu (%.2f Hz) sim=%llu (%.3f Hz, err=%.4f%%) "
           "zero_tick=%llu multi_tick=%llu anim_err=%.4f%% audio_err=%.4f%% ring_ovf=%llu ring_und=%llu\n",
           name, wall_s, (unsigned long long)st.render_frames, actual_render_hz,
           (unsigned long long)st.sim_ticks, actual_sim_hz, sim_err_pct,
           (unsigned long long)st.zero_tick_renders, (unsigned long long)st.multi_tick_renders,
           anim_err_pct, audio_err_pct,
           (unsigned long long)st.audio_overflows, (unsigned long long)st.audio_underruns);

    return st;
}

typedef struct {
    uint64_t num_ns;
    uint64_t den;
    uint64_t rem;
} RationalDelta;

static uint64_t fixed_rate_delta(void *ctx, uint64_t frame_index)
{
    (void)frame_index;
    RationalDelta *r = ctx;
    const uint64_t total = r->num_ns + r->rem;
    const uint64_t dt = total / r->den;
    r->rem = total % r->den;
    return dt;
}

typedef struct {
    uint32_t rng;
    uint64_t min_ns;
    uint64_t max_ns;
} JitterDelta;

static uint64_t jitter_delta(void *ctx, uint64_t frame_index)
{
    (void)frame_index;
    JitterDelta *j = ctx;
    j->rng = j->rng * 1664525u + 1013904223u;
    const uint64_t span = j->max_ns - j->min_ns + 1;
    return j->min_ns + ((uint64_t)j->rng % span);
}

static void assert_real_time_locked(const DecoupleStats *st, double expected_render_hz,
                                    int check_render_hz, int check_audio_clean)
{
    const double wall_s = (double)st->wall_ns / 1e9;
    const double sim_hz = (double)st->sim_ticks / wall_s;
    const double sim_err = fabs(sim_hz - NTSC_VI_HZ) / NTSC_VI_HZ;
    CHECK(sim_err < 0.005); /* strictly under 0.5% tolerance */

    const double expected_anim_s = wall_s * n64c_audio_nominal_ratio();
    const double anim_err = fabs(st->anim_guest_s - expected_anim_s) / expected_anim_s;
    CHECK(anim_err < 0.005);

    const double audio_task_hz = (double)st->audio_tasks / wall_s;
    const double audio_task_err = fabs(audio_task_hz - NTSC_VI_HZ) / NTSC_VI_HZ;
    CHECK(audio_task_err < 0.005);
    CHECK(st->audio_tasks == st->sim_ticks);

    const double expected_samples = wall_s * (double)AUDIO_RATE * n64c_audio_nominal_ratio();
    const double sample_err = fabs((double)st->audio_samples_produced - expected_samples) / expected_samples;
    CHECK(sample_err < 0.005);

    if (check_render_hz) {
        const double render_hz = (double)st->render_frames / wall_s;
        const double render_err = fabs(render_hz - expected_render_hz) / expected_render_hz;
        CHECK(render_err < 0.005);
    }
    if (check_audio_clean) {
        CHECK(st->audio_overflows == 0);
        CHECK(st->audio_underruns == 0);
        CHECK(st->audio_state == S_PLAY);
    }
}

/* 1. Sweep fixed display refresh rates: 30, 60, 90, 120, 144, and 240 Hz (both 60 Hz and 30 Hz game periods). */
static void test_fixed_refresh_rates(void)
{
    static const uint32_t rates[] = {30, 60, 90, 120, 144, 240};
    const uint64_t duration_ns = 10010000000ull; /* 10.01 s = exactly 600 NTSC VIs */

    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const uint32_t hz = rates[i];
        char label[32];
        snprintf(label, sizeof label, "fixed_%uHz", hz);
        RationalDelta rd = {.num_ns = 1000000000ull, .den = hz, .rem = 0};
        const DecoupleStats st = run_decoupled_scenario(label, duration_ns, fixed_rate_delta, &rd, 2, 1);
        assert_real_time_locked(&st, (double)hz, 1, 1);
        if (hz < 60) {
            /* 30 Hz display must run multiple sim ticks per render pass to stay at 1.0x real time. */
            CHECK(st.multi_tick_renders > 0);
            CHECK(st.zero_tick_renders == 0);
        } else if (hz > 60) {
            /* High refresh rates (90, 120, 144, 240 Hz) must present zero-tick interpolated render passes. */
            CHECK(st.zero_tick_renders > 0);
            CHECK(st.multi_tick_renders == 0);
        }
    }
}

/* 2. Fast non-blocking and triple-buffered vsync swaps (2.0 ms and 8.333 ms swap returns). */
static void test_fast_triple_buffered_swaps(void)
{
    const uint64_t duration_ns = 10010000000ull; /* 10.01 s */

    /* 2.0 ms triple-buffered eglSwapBuffers returning immediately (500 Hz render pass rate). */
    RationalDelta swap_2ms = {.num_ns = 2000000ull, .den = 1, .rem = 0};
    const DecoupleStats st2 = run_decoupled_scenario("triplebuf_2ms", duration_ns, fixed_rate_delta, &swap_2ms, 1, 1);
    assert_real_time_locked(&st2, 500.0, 1, 1);
    CHECK(st2.sim_ticks == 600);
    CHECK(st2.zero_tick_renders == st2.render_frames - st2.sim_ticks);

    /* 8.333 ms swaps (120 Hz SurfaceFlinger while display refresh_hz may be misreported as 60 Hz). */
    RationalDelta swap_8ms = {.num_ns = 25000000ull, .den = 3, .rem = 0};
    const DecoupleStats st8 = run_decoupled_scenario("vsync_8.33ms_120Hz", duration_ns, fixed_rate_delta, &swap_8ms, 2, 1);
    assert_real_time_locked(&st8, 120.0, 1, 1);
    CHECK(st8.sim_ticks >= 599 && st8.sim_ticks <= 601);
    CHECK(st8.zero_tick_renders > 500);
}

/* 3. Variable jittered frame deltas (random 1.5 ms to 24 ms render frames, as on mobile thermal throttling). */
static void test_variable_jittered_deltas(void)
{
    const uint64_t duration_ns = 15000000000ull; /* 15 s */
    JitterDelta jd = {.rng = 0x51a7c0deu, .min_ns = 1500000ull, .max_ns = 24000000ull};
    const DecoupleStats st = run_decoupled_scenario("jitter_1.5_to_24ms", duration_ns, jitter_delta, &jd, 2, 1);
    assert_real_time_locked(&st, 0.0, 0, 1);
    CHECK(st.zero_tick_renders > 0);
    CHECK(st.multi_tick_renders > 0);
}

/* 4. Stall recovery (500 ms and 5 s hitches clamped to 250 ms and step budget; zero spiral of death; clean 1.0x after). */
static void test_stall_recovery(void)
{
    N64cLoopClock sim;
    uint64_t now_ns = 5000000000ull;
    n64c_loop_clock_init(&sim, 1, now_ns);

    /* 500 ms stall: elapsed clamped to 250 ms (~14.98 VIs), stepped bounded by max_steps = 8. */
    now_ns += 500000000ull;
    N64cLoopStep s1 = n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(s1.elapsed_ns == N64C_SIM_MAX_ELAPSED_NS);
    CHECK(s1.steps == NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(s1.dropped_ns > 250000000ull);
    CHECK(s1.alpha >= 0.0 && s1.alpha < 1.0);

    /* 5 second background/GC stall: still clamped cleanly, zero overflow, bounded steps. */
    now_ns += 5000000000ull;
    N64cLoopStep s2 = n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(s2.elapsed_ns == N64C_SIM_MAX_ELAPSED_NS);
    CHECK(s2.steps == NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(s2.dropped_ns >= 4750000000ull);

    /* Backwards monotonic timestamp is safely clamped to 0 delta. */
    N64cLoopStep sb = n64c_loop_clock_advance(&sim, now_ns - 1000000ull, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(sb.steps == 0 && sb.elapsed_ns == 0 && sb.dropped_ns == 0);

    /* Immediately after recovery, 10.01 s of 120 Hz frames run at exact 1.0x real time (600 ticks). */
    const uint64_t ticks_before = sim.tick.ticks;
    RationalDelta rd = {.num_ns = 25000000ull, .den = 3, .rem = 0};
    const uint64_t rec_start = now_ns;
    while (now_ns - rec_start < 10010000000ull) {
        now_ns += fixed_rate_delta(&rd, 0);
        (void)n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    }
    const uint64_t rec_ticks = sim.tick.ticks - ticks_before;
    const double rec_wall_s = (double)(now_ns - rec_start) / 1e9;
    const double rec_hz = (double)rec_ticks / rec_wall_s;
    const double rec_err = fabs(rec_hz - NTSC_VI_HZ) / NTSC_VI_HZ;
    CHECK(rec_err < 0.005);
    printf("decouple stall_recovery           after_stall_ticks=%llu (%.3f Hz, err=%.4f%%)\n",
           (unsigned long long)rec_ticks, rec_hz, rec_err * 100.0);
}

/* 5. Exact zero-drift long-run check (1001 s at 120 Hz and 240 Hz yields exactly 60000 NTSC VIs) and speed scaling. */
static void test_zero_drift_and_speeds(void)
{
    N64cLoopClock sim;
    uint64_t now_ns = 0;
    n64c_loop_clock_init(&sim, 1, now_ns);
    /* 1001 seconds at 240 Hz (240240 render passes) must produce exactly 60000 ticks with 0 accumulator remainder. */
    RationalDelta rd240 = {.num_ns = 1000000000ull, .den = 240, .rem = 0};
    for (uint64_t i = 0; i < 240240ull; ++i) {
        now_ns += fixed_rate_delta(&rd240, i);
        (void)n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    }
    CHECK(now_ns == 1001000000000ull);
    CHECK(sim.tick.ticks == 60000ull && sim.tick.accumulator == 0);

    /* Speed 2x produces exactly 1200 ticks in 10.01 s; speed 0 (uncapped/seek) steps 1 tick per pass with 0 wait. */
    n64c_loop_clock_init(&sim, 2, 0);
    now_ns = 0;
    for (uint64_t i = 0; i < 1001; ++i) {
        now_ns += 10000000ull; /* 10 ms */
        (void)n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    }
    CHECK(sim.tick.ticks == 1200ull && sim.tick.accumulator == 0);

    n64c_loop_clock_init(&sim, 0, 0);
    N64cLoopStep uncapped = n64c_loop_clock_advance(&sim, 0, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(uncapped.steps == 1 && n64c_loop_clock_next_ns(&sim) == 0);

    /* n64c_loop_clock_next_ns wakes cleanly at or past the exact next tick boundary. */
    n64c_loop_clock_init(&sim, 1, 1000);
    N64cLoopStep half = n64c_loop_clock_advance(&sim, 1000 + 8000000ull, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(half.steps == 0);
    const uint64_t wait_ns = n64c_loop_clock_next_ns(&sim);
    CHECK(wait_ns > 0 && wait_ns < 9000000ull);
    N64cLoopStep woke = n64c_loop_clock_advance(&sim, sim.last_ns + wait_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(woke.steps == 1);
}

/* 6. Heavy non-deferred GPU render in paced unlocked mode (e.g. 65 ms/task like Arena Select on mobile/iGPU):
 *    yielding the catch-up burst after 1 live GPU frame prevents the 4-tasks-per-present death spiral,
 *    quadrupling presented FPS and cutting input latency 4x while keeping sim.tick.ticks equal to simulated ticks. */
static void test_heavy_gpu_burst_yield(void)
{
    N64cLoopClock sim;
    uint64_t now_ns = 1000000000ull;
    const uint64_t end_ns = now_ns + 5000000000ull; /* 5 s */
    const uint64_t gpu_task_ns = 65000000ull;       /* 65 ms per live GPU frame */
    n64c_loop_clock_init(&sim, 1, now_ns);
    n64c_loop_clock_prime(&sim);

    uint64_t presents = 0, sim_ticks = 0, live_gpu_tasks = 0, max_present_gap_ns = 0;
    uint64_t last_present_ns = now_ns;
    while (now_ns < end_ns) {
        const N64cLoopStep step = n64c_loop_clock_advance(&sim, now_ns, NATIVE_SIM_MAX_STEPS_DEFAULT);
        const uint64_t burst_start = now_ns;
        int burst_live_gpu = 0;
        for (uint32_t s = 0; s < step.steps; ++s) {
            sim_ticks++;
            /* Guest submits a GPU frame every 2 VIs (30 Hz). */
            if ((sim_ticks % 2) == 0) {
                now_ns += gpu_task_ns;
                live_gpu_tasks++;
                burst_live_gpu = 1;
            } else {
                now_ns += 500000ull; /* 0.5 ms CPU-only VI */
            }
            const uint64_t elapsed = now_ns - burst_start;
            if (n64c_sim_clock_burst_should_yield(burst_live_gpu, s, step.steps, elapsed, 1)) {
                n64c_loop_clock_drop_steps(&sim, step.steps - 1 - s);
                break;
            }
        }
        if (step.steps == 0) now_ns += 1000000ull;
        presents++;
        const uint64_t gap = now_ns - last_present_ns;
        if (gap > max_present_gap_ns) max_present_gap_ns = gap;
        last_present_ns = now_ns;
    }
    const double wall_s = (double)(now_ns - 1000000000ull) / 1e9;
    const double fps = (double)presents / wall_s;
    CHECK(sim.tick.ticks == sim_ticks);
    CHECK(fps >= 13.0);
    CHECK(max_present_gap_ns < 90000000ull); /* < 90 ms instead of 260+ ms 4-frame spiral */
    CHECK(live_gpu_tasks <= presents + 1);   /* never stacks 4 unpresented GPU frames */
    printf("decouple heavy_gpu_yield          presents=%llu (%.1f/s) live_gpu=%llu max_gap=%.1fms\n",
           (unsigned long long)presents, fps, (unsigned long long)live_gpu_tasks,
           (double)max_present_gap_ns / 1e6);
}

int main(void)
{
    test_fixed_refresh_rates();
    test_fast_triple_buffered_swaps();
    test_variable_jittered_deltas();
    test_stall_recovery();
    test_zero_drift_and_speeds();
    test_heavy_gpu_burst_yield();
    printf("fps_decouple: %s (checks=%u fails=%u)\n", fails ? "FAIL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
