/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pure C unit test of the guest-clock audio resampling model and derived latency budget (snd_dma.h, pacing.h).
 * Simulates full 1-hour runs of a 60 Hz guest clock paced at NTSC 60000/1001 Hz against host audio devices
 * drifting by +-100 ppm and +-200 ppm, verifying zero skips, zero underruns, bounded fill, and waveform continuity. */
#include "../../code/audio/snd_dma.h"
#include "../boot/pacing.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void test_derived_budget(void)
{
    static const unsigned rates[] = {8000, 22050, 32000, 44100, 48000};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const unsigned r = rates[i];
        const size_t target = S_TargetFrames(r);
        const size_t cap = S_CapacityFrames(r);
        const unsigned ramp = S_RampFrames(r);
        CHECK(target == (size_t)r * S_TARGET_VIS / S_GUEST_VI_HZ);
        CHECK(cap == ((size_t)r * S_CAPACITY_VIS + S_GUEST_VI_HZ - 1) / S_GUEST_VI_HZ);
        CHECK(cap >= target + ((size_t)r * S_CATCHUP_VIS + S_GUEST_VI_HZ - 1) / S_GUEST_VI_HZ);
        CHECK(ramp == r / S_RAMP_CUTOFF_HZ && ramp >= 1);
        /* 3 VIs of guest steps always primes the target budget. */
        unsigned frac = 0;
        size_t sum = 0;
        for (unsigned v = 0; v < S_TARGET_VIS; ++v) {
            frac += r;
            sum += frac / S_GUEST_VI_HZ;
            frac %= S_GUEST_VI_HZ;
        }
        CHECK(sum >= target);
    }
    /* One definition of the guest retrace rate (vi_rate.h) feeds the audio, the pacing and the guest clock. */
    CHECK((unsigned)S_GUEST_VI_HZ == (unsigned)OS_VI_GUEST_HZ && (unsigned)N64C_GUEST_VI_HZ == (unsigned)OS_VI_GUEST_HZ);
    CHECK(OS_VI_GUEST_HZ == 60u);
    CHECK(fabs(n64c_audio_nominal_ratio() - 1000.0 / 1001.0) < 1e-12);
}

/* Simulate a 60 Hz guest paced at 60000/1001 Hz against a host audio device with fractional crystal error drift_ppm
 * (e.g. +100, -100, +200, -200) over the requested number of wall seconds. */
static void simulate_drift(unsigned rate, S_PcmFormat format, double drift_ppm, unsigned seconds)
{
    S_PcmRing ring = {.format = format};
    S_EnableClockSync(&ring, n64c_audio_nominal_ratio());

    const size_t target = S_TargetFrames(rate);
    const size_t cap = S_CapacityFrames(rate);
    const unsigned vi_max = (rate + S_GUEST_VI_HZ - 1) / S_GUEST_VI_HZ;
    const double nominal = n64c_audio_nominal_ratio();
    const double device_scale = 1.0 + drift_ppm * 1e-6;
    const double expected_ratio = nominal / device_scale;
    const double frames_per_vi_device = ((double)rate / nominal) / (double)S_GUEST_VI_HZ * device_scale;

    int16_t s16_in[2048 * 2], s16_out[2048 * 2];
    float f32_in[2048 * 2], f32_out[2048 * 2];
    CHECK(vi_max <= 2048);

    unsigned prod_frac = 0;
    uint64_t prod_sample = 0;
    double dev_accum = 0.0;
    double prev_out_l = 0.0;
    bool have_prev_out = false;
    double max_step = 0.0;

    /* 440 Hz test sine wave: max sample-to-sample delta is 2*pi*440/rate (~0.125 at 22050 Hz, ~0.058 at 48000 Hz). */
    const double omega = 2.0 * 3.14159265358979323846 * 440.0 / (double)rate;
    const double cos_w = cos(omega);
    const double sin_w = sin(omega);
    const double allowed_step = 2.5 * omega;

    /* Prime the ring with S_TARGET_VIS guest VIs before steady-state measurement. */
    for (unsigned v = 0; v < S_TARGET_VIS; ++v) {
        prod_frac += rate;
        const size_t n = prod_frac / S_GUEST_VI_HZ;
        prod_frac %= S_GUEST_VI_HZ;
        double cr = cos(omega * (double)prod_sample) * 0.5;
        double si = sin(omega * (double)prod_sample) * 0.5;
        prod_sample += n;
        for (size_t i = 0; i < n; ++i) {
            const double s = si;
            const double next_cr = cr * cos_w - si * sin_w;
            const double next_si = cr * sin_w + si * cos_w;
            cr = next_cr;
            si = next_si;
            if (format == S_PCM_S16) {
                s16_in[2 * i] = (int16_t)(s * 32000.0);
                s16_in[2 * i + 1] = (int16_t)(-s * 32000.0);
            } else {
                f32_in[2 * i] = (float)s;
                f32_in[2 * i + 1] = (float)(-s);
            }
        }
        S_QueuePcm(&ring, format == S_PCM_S16 ? (const void *)s16_in : (const void *)f32_in, n, rate);
    }

    size_t min_fill = cap, max_fill = 0;
    const unsigned total_vis = seconds * S_GUEST_VI_HZ;
    double ratio_sum = 0.0;
    unsigned ratio_samples = 0;
    for (unsigned v = 0; v < total_vis; ++v) {
        prod_frac += rate;
        const size_t n_in = prod_frac / S_GUEST_VI_HZ;
        prod_frac %= S_GUEST_VI_HZ;
        double cr = cos(omega * (double)prod_sample) * 0.5;
        double si = sin(omega * (double)prod_sample) * 0.5;
        prod_sample += n_in;
        for (size_t i = 0; i < n_in; ++i) {
            const double s = si;
            const double next_cr = cr * cos_w - si * sin_w;
            const double next_si = cr * sin_w + si * cos_w;
            cr = next_cr;
            si = next_si;
            if (format == S_PCM_S16) {
                s16_in[2 * i] = (int16_t)(s * 32000.0);
                s16_in[2 * i + 1] = (int16_t)(-s * 32000.0);
            } else {
                f32_in[2 * i] = (float)s;
                f32_in[2 * i + 1] = (float)(-s);
            }
        }
        S_QueuePcm(&ring, format == S_PCM_S16 ? (const void *)s16_in : (const void *)f32_in, n_in, rate);

        dev_accum += frames_per_vi_device;
        const size_t n_out = (size_t)dev_accum;
        dev_accum -= (double)n_out;
        CHECK(n_out <= 2048);
        S_PaintPcm(&ring, format == S_PCM_S16 ? (void *)s16_out : (void *)f32_out, n_out, rate);

        /* After the initial blend ramp settles, inspect fill bounds and waveform continuity. */
        if (v >= 2) {
            if (ring.queued < min_fill) min_fill = ring.queued;
            if (ring.queued > max_fill) max_fill = ring.queued;
            if (v >= total_vis - 3600u) {
                ratio_sum += S_ClockRatio(&ring);
                ratio_samples++;
            }
            /* Check continuity on first 10 seconds and final 10 seconds to keep runtime fast. */
            if (v < 600 || v >= total_vis - 600) {
                for (size_t i = 0; i < n_out; ++i) {
                    const double cur = format == S_PCM_S16 ? (double)s16_out[2 * i] / 32000.0 : (double)f32_out[2 * i];
                    if (have_prev_out) {
                        const double step = fabs(cur - prev_out_l);
                        if (step > max_step) max_step = step;
                    }
                    prev_out_l = cur;
                    have_prev_out = true;
                }
            } else {
                have_prev_out = false;
            }
        }
    }

    const double mean_ratio = ratio_sum / (double)ratio_samples;
    const double mean_err_ppm = fabs(mean_ratio - expected_ratio) / expected_ratio * 1e6;
    const double integ_ratio = ring.nominal_ratio * (1.0 + ring.integrator);
    const double integ_err_ppm = fabs(integ_ratio - expected_ratio) / expected_ratio * 1e6;
    const double inst_err_ppm = fabs(S_ClockRatio(&ring) - expected_ratio) / expected_ratio * 1e6;
    CHECK(ring.overflows == 0);
    CHECK(ring.underruns == 0);
    CHECK(ring.state == S_PLAY);
    CHECK(min_fill > target / 2 && max_fill < target + target / 2);
    CHECK(mean_err_ppm < 2.0);
    CHECK(integ_err_ppm < 2.0);
    CHECK(inst_err_ppm < 50.0);
    CHECK(max_step < allowed_step);
    printf("ok   %us rate=%u fmt=%s drift=%+.0fppm fill=[%zu..%zu]/%zu mean_err=%.2fppm integ_err=%.2fppm inst_err=%.2fppm max_step=%.4f\n",
           seconds, rate, format == S_PCM_S16 ? "s16" : "f32", drift_ppm, min_fill, max_fill, cap, mean_err_ppm,
           integ_err_ppm, inst_err_ppm, max_step);
}

/* Genuine stalls and bursts still enter clean named fade/blend stops and increment counters. */
static void test_stall_and_burst_counters(void)
{
    const unsigned rate = 22050;
    const size_t target = S_TargetFrames(rate);
    const size_t cap = S_CapacityFrames(rate);
    S_PcmRing ring = {.format = S_PCM_F32};
    S_EnableClockSync(&ring, n64c_audio_nominal_ratio());

    float in[4096 * 2], out[4096 * 2];
    for (size_t i = 0; i < 4096; ++i) {
        in[2 * i] = 0.5f;
        in[2 * i + 1] = -0.5f;
    }

    S_QueuePcm(&ring, in, target, rate);
    CHECK(ring.overflows == 0 && ring.underruns == 0);
    S_PaintPcm(&ring, out, target + 256, rate);
    CHECK(ring.underruns == 1);
    CHECK(ring.state == S_BUFFERING);

    S_QueuePcm(&ring, in, cap + 100, rate);
    CHECK(ring.overflows == 1);
    S_PaintPcm(&ring, out, 256, rate);
    CHECK(ring.state == S_PLAY);
    CHECK(ring.overflows == 1 && ring.underruns == 1);
}

int main(int argc, char **argv)
{
    test_derived_budget();
    test_stall_and_burst_counters();
    if (argc < 2 || strcmp(argv[1], "--sweep") != 0) {
        /* The unit run stops here. --sweep simulates the drift runs below (slice, n64c_audio_clock_sweep). */
        printf("audio_clock: %s\n", fails ? "FAIL" : "ok");
        return fails ? 1 : 0;
    }
    /* Full simulated hour at both 48 kHz S16 and 22.05 kHz F32, plus 10-minute sweeps across +-100/200 ppm. */
    simulate_drift(48000, S_PCM_S16, +200.0, 3600);
    simulate_drift(22050, S_PCM_F32, -200.0, 3600);
    simulate_drift(48000, S_PCM_S16, 0.0, 600);
    simulate_drift(48000, S_PCM_S16, +100.0, 600);
    simulate_drift(48000, S_PCM_S16, -100.0, 600);
    simulate_drift(48000, S_PCM_F32, -200.0, 600);
    simulate_drift(22050, S_PCM_F32, 0.0, 600);
    simulate_drift(22050, S_PCM_F32, +200.0, 600);
    printf("audio_clock: %s\n", fails ? "FAIL" : "ok");
    return fails ? 1 : 0;
}
