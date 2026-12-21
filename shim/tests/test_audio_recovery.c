/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression tests for clean cross-platform audio underrun recovery and SDL3 audio frame configuration. */
#include "../../code/audio/audio_sink.h"
#include "../../code/audio/snd_dma.h"
#include "../boot/pacing.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static int checks;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

enum { RATE = 48000, ONE_VI = RATE / S_GUEST_VI_HZ, PREFILL = RATE * S_TARGET_VIS / S_GUEST_VI_HZ,
       RAMP = RATE / S_RAMP_CUTOFF_HZ };

static void fill_s16(int16_t *pcm, size_t frames, int16_t left, int16_t right)
{
    for (size_t i = 0; i < frames; ++i) {
        pcm[2 * i] = left;
        pcm[2 * i + 1] = right;
    }
}

static void fill_f32(float *pcm, size_t frames, float left, float right)
{
    for (size_t i = 0; i < frames; ++i) {
        pcm[2 * i] = left;
        pcm[2 * i + 1] = right;
    }
}

/* Minor host jitter: one guest VI arrives mid-fade-out after an underrun. The ring must blend smoothly back into
 * S_PLAY without dropping to a 50 ms silence hole or clicking. */
static void test_fadeout_mid_recovery_s16(void)
{
    S_PcmRing ring = {.format = S_PCM_S16};
    int16_t in[PREFILL * 2], out[(PREFILL + RAMP * 2) * 2];
    fill_s16(in, PREFILL, 24000, -16000);

    S_QueuePcm(&ring, in, PREFILL, RATE);
    S_PaintPcm(&ring, out, PREFILL + RAMP / 2, RATE);
    CHECK(ring.underruns == 1);
    CHECK(ring.state == S_FADE_OUT);
    const int16_t last_l = out[2 * (PREFILL + RAMP / 2 - 1)];
    CHECK(last_l > 4000 && last_l < 20000);

    /* One guest VI arrives before the fade completes. */
    S_QueuePcm(&ring, in, ONE_VI, RATE);
    S_PaintPcm(&ring, out, RAMP + 32, RATE);
    CHECK(ring.state == S_PLAY);

    /* No silence hole and smooth per-sample transition. */
    int16_t prev = last_l;
    bool hit_zero = false;
    int max_step = 0;
    for (size_t i = 0; i < RAMP + 32; ++i) {
        const int16_t cur = out[2 * i];
        if (cur == 0) hit_zero = true;
        const int step = abs((int)cur - (int)prev);
        if (step > max_step) max_step = step;
        prev = cur;
    }
    CHECK(!hit_zero);
    CHECK(max_step <= 400);
    CHECK(out[2 * (RAMP + 16)] == 24000 && out[2 * (RAMP + 16) + 1] == -16000);
}

static void test_fadeout_mid_recovery_f32(void)
{
    S_PcmRing ring = {.format = S_PCM_F32};
    S_EnableClockSync(&ring, n64c_audio_nominal_ratio());
    float in[PREFILL * 2], out[(PREFILL + RAMP * 2) * 2];
    fill_f32(in, PREFILL, 0.6f, -0.4f);

    S_QueuePcm(&ring, in, PREFILL, RATE);
    S_PaintPcm(&ring, out, PREFILL + RAMP / 2, RATE);
    CHECK(ring.underruns == 1);
    CHECK(ring.state == S_FADE_OUT);
    const float last_l = out[2 * (PREFILL + RAMP / 2 - 1)];
    CHECK(last_l > 0.1f && last_l < 0.55f);

    S_QueuePcm(&ring, in, ONE_VI, RATE);
    S_PaintPcm(&ring, out, RAMP + 32, RATE);
    CHECK(ring.state == S_PLAY);

    float prev = last_l;
    bool hit_zero = false;
    float max_step = 0.0f;
    for (size_t i = 0; i < RAMP + 32; ++i) {
        const float cur = out[2 * i];
        if (cur == 0.0f) hit_zero = true;
        const float step = fabsf(cur - prev);
        if (step > max_step) max_step = step;
        prev = cur;
    }
    CHECK(!hit_zero);
    CHECK(max_step <= 0.015f);
    CHECK(fabsf(out[2 * (RAMP + 16)] - 0.6f) < 1e-4f);
}

/* After an underrun completes fade-out into S_BUFFERING, resuming must take 1 guest VI (16.7 ms), not a 3-VI
 * (50 ms) silence hole. */
static void test_buffering_fast_recovery(void)
{
    S_PcmRing ring = {.format = S_PCM_S16};
    int16_t in[PREFILL * 2], out[(PREFILL + RAMP + 8) * 2];
    fill_s16(in, PREFILL, 20000, -10000);

    S_QueuePcm(&ring, in, PREFILL, RATE);
    S_PaintPcm(&ring, out, PREFILL + RAMP + 2, RATE);
    CHECK(ring.underruns == 1);
    CHECK(ring.state == S_BUFFERING);

    /* Queue 1 VI (16.7 ms): must resume immediately instead of waiting for 3 VIs (50 ms). */
    S_QueuePcm(&ring, in, ONE_VI, RATE);
    S_PaintPcm(&ring, out, RAMP + 8, RATE);
    CHECK(ring.state == S_PLAY);
    CHECK(out[2 * RAMP] == 20000 && out[2 * RAMP + 1] == -10000);
}

/* Cold start and explicit reset must still require the full 3-VI prefill budget. */
static void test_cold_prefill_preserved(void)
{
    S_PcmRing ring = {.format = S_PCM_S16};
    int16_t in[PREFILL * 2], out[ONE_VI * 2];
    fill_s16(in, PREFILL, 18000, -18000);

    S_QueuePcm(&ring, in, ONE_VI * (S_TARGET_VIS - 1), RATE);
    S_PaintPcm(&ring, out, 64, RATE);
    CHECK(ring.state == S_BUFFERING);
    CHECK(out[0] == 0 && out[1] == 0);

    S_QueuePcm(&ring, in, ONE_VI, RATE);
    S_PaintPcm(&ring, out, RAMP + 4, RATE);
    CHECK(ring.state == S_PLAY);
    CHECK(out[2 * RAMP] == 18000);

    S_ResetSoundBuffer(&ring);
    S_QueuePcm(&ring, in, ONE_VI, RATE);
    S_PaintPcm(&ring, out, 64, RATE);
    CHECK(ring.state == S_BUFFERING);
    CHECK(out[0] == 0 && out[1] == 0);
}

/* Cross-platform SDL3 audio callback sizing hint avoids brittle 2 ms MMAP callbacks without overriding user config. */
static void test_sdl_audio_hints(void)
{
    SDL_ResetHints();
    mw_audio_name_hints();
    const char *frames = SDL_GetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
    CHECK(frames != NULL);
    const int val = frames ? atoi(frames) : 0;
    CHECK(val >= 256 && val <= 1024);

    /* An explicit user override must be preserved. */
    SDL_ResetHints();
    CHECK(SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256", SDL_HINT_NORMAL));
    mw_audio_name_hints();
    const char *override = SDL_GetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
    CHECK(override != NULL && strcmp(override, "256") == 0);
}

int main(void)
{
    test_fadeout_mid_recovery_s16();
    test_fadeout_mid_recovery_f32();
    test_buffering_fast_recovery();
    test_cold_prefill_preserved();
    test_sdl_audio_hints();
    printf("audio_recovery: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
