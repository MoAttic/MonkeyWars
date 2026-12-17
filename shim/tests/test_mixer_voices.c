/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/mixer_voice.h"
#include "test_check.h"
#include <math.h>

static void check(const char *name, bool condition) { Test_Check(condition, name); }

static void sample(const char *name, const float *frames, size_t i, float left, float right)
{
    check(name, fabsf(frames[2 * i] - left) < 0.00001f && fabsf(frames[2 * i + 1] - right) < 0.00001f);
}

int main(void)
{
    MixerSynth *synth = mixer_synth_create(2, 1, 8);
    if (!synth) return 1;
    MixerVoice *a = mixer_voice_alloc(synth), *b = mixer_voice_alloc(synth);
    if (!a || !b) return 1;
    check("pool full", mixer_voice_alloc(synth) == NULL);
    int16_t pcm[] = {0, 16384, 0, -16384};
    const MixerWave wave = {.pcm = pcm, .count = 4};
    float out[12];
    check("start", mixer_voice_start(a, &wave, 0.5f, 1, 0, 0, 0));
    mixer_synth_render(synth, out, 3);
    sample("first sample", out, 0, 0, 0);
    sample("fractional pitch", out, 1, 0.25f, 0);
    sample("whole sample", out, 2, 0.5f, 0);
    check("set pitch", mixer_voice_set_pitch(a, 1));
    mixer_voice_set_pan(a, 127);
    mixer_voice_set_volume(a, 0.5f, 0);
    mixer_synth_render(synth, out, 1);
    sample("changed pan and volume", out, 0, 0, 0.125f);
    mixer_synth_render(synth, out, 1);
    sample("changed pitch", out, 0, 0, -0.125f);
    mixer_voice_stop(a);
    mixer_synth_render(synth, out, 1);
    sample("stop", out, 0, 0, 0);

    int16_t body[] = {16384, 16384, 16384, -16384}, wrapped[] = {8192, 4096};
    const MixerWave loop = {.pcm = body, .count = 4, .loopStart = 1, .loopEnd = 3,
                            .loopCount = 1, .loopPcm = wrapped};
    check("loop start", mixer_voice_start(a, &loop, 1, 1, 0, 0, 2));
    mixer_synth_render(synth, out, 6);
    sample("attack zero", out, 0, 0, 0);
    sample("attack midpoint", out, 1, 0.25f, 0);
    sample("attack end", out, 2, 0.5f, 0);
    sample("loop history first", out, 3, 0.25f, 0);
    sample("loop history second", out, 4, 0.125f, 0);
    sample("finite loop tail", out, 5, -0.5f, 0);
    mixer_synth_render(synth, out, 1);
    sample("natural stop", out, 0, 0, 0);

    const MixerWave steady = {.pcm = body, .count = 3};
    check("voice A", mixer_voice_start(a, &steady, 1, 1, 0, 0, 0));
    check("voice B", mixer_voice_start(b, &steady, 1, 0.5f, 64, 0, 0));
    mixer_voice_set_volume(a, 0, 2);
    mixer_synth_render(synth, out, 3);
    const float angle = 64 * (1.57079632679f / 127);
    const float left = cosf(angle) * 0.25f, right = sinf(angle) * 0.25f;
    sample("sum", out, 0, 0.5f + left, right);
    sample("release midpoint", out, 1, 0.25f + left, right);
    sample("release end", out, 2, left, right);

    /* A synthetic bank effect parameter set: two-frame delay, feedback and stereo return. */
    check("aux config", mixer_synth_set_reverb(synth, 0, (MixerReverbTap){2, 0.5f, 0, 1, 0.5f}));
    check("unstable feedback refused", !mixer_synth_set_reverb(synth, 0, (MixerReverbTap){2, 1, 0, 1, 1}));
    const MixerWave impulse = {.pcm = body, .count = 1};
    check("impulse", mixer_voice_start(a, &impulse, 1, 1, 0, 0, 0));
    mixer_voice_set_send(a, 0.5f);
    mixer_synth_render(synth, out, 5);
    sample("dry", out, 0, 0.5f, 0);
    sample("delay", out, 1, 0, 0);
    sample("wet return", out, 2, 0.25f, 0.125f);
    sample("feedback", out, 4, 0.125f, 0.0625f);
    mixer_voice_free(a);
    check("slot reclaimed", mixer_voice_alloc(synth) == a);
    mixer_synth_destroy(synth);
    puts("mixer_voices ok");
    return 0;
}
