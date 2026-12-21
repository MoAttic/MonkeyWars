/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_synth.h"
#include "test_check.h"
#include <math.h>

static void check(const char *name, bool condition) { Test_Check(condition, name); }

static void sample(const char *name, const float *frames, size_t i, float left, float right)
{
    check(name, fabsf(frames[2 * i] - left) < 0.00001f && fabsf(frames[2 * i + 1] - right) < 0.00001f);
}

int main(void)
{
    MixerSynth *synth = S_SynthCreate(2, 1, 8);
    if (!synth) return 1;
    MixerVoice *a = S_SynthVoiceAlloc(synth), *b = S_SynthVoiceAlloc(synth);
    if (!a || !b) return 1;
    check("pool full", S_SynthVoiceAlloc(synth) == NULL);
    int16_t pcm[] = {0, 16384, 0, -16384};
    const MixerWave wave = {.pcm = pcm, .count = 4};
    float out[12];
    check("start", S_SynthVoiceStart(a, &wave, 0.5f, 1, 0, 0, 0));
    S_SynthRender(synth, out, 3);
    sample("first sample", out, 0, 0, 0);
    sample("fractional pitch", out, 1, 0.25f, 0);
    sample("whole sample", out, 2, 0.5f, 0);
    check("set pitch", S_SynthVoiceSetPitch(a, 1));
    S_SynthVoiceSetPan(a, 127);
    S_SynthVoiceSetVolume(a, 0.5f, 0);
    S_SynthRender(synth, out, 1);
    sample("changed pan and volume", out, 0, 0, 0.125f);
    S_SynthRender(synth, out, 1);
    sample("changed pitch", out, 0, 0, -0.125f);
    S_SynthVoiceStop(a);
    S_SynthRender(synth, out, 1);
    sample("stop", out, 0, 0, 0);

    int16_t body[] = {16384, 16384, 16384, -16384}, wrapped[] = {8192, 4096};
    const MixerWave loop = {.pcm = body, .count = 4, .loopStart = 1, .loopEnd = 3,
                            .loopCount = 1, .loopPcm = wrapped};
    check("loop start", S_SynthVoiceStart(a, &loop, 1, 1, 0, 0, 2));
    S_SynthRender(synth, out, 6);
    sample("attack zero", out, 0, 0, 0);
    sample("attack midpoint", out, 1, 0.25f, 0);
    sample("attack end", out, 2, 0.5f, 0);
    sample("loop history first", out, 3, 0.25f, 0);
    sample("loop history second", out, 4, 0.125f, 0);
    sample("finite loop tail", out, 5, -0.5f, 0);
    S_SynthRender(synth, out, 1);
    sample("natural stop", out, 0, 0, 0);

    const MixerWave steady = {.pcm = body, .count = 3};
    check("voice A", S_SynthVoiceStart(a, &steady, 1, 1, 0, 0, 0));
    check("voice B", S_SynthVoiceStart(b, &steady, 1, 0.5f, 64, 0, 0));
    S_SynthVoiceSetVolume(a, 0, 2);
    S_SynthRender(synth, out, 3);
    const float angle = 64 * (1.57079632679f / 127);
    const float left = cosf(angle) * 0.25f, right = sinf(angle) * 0.25f;
    sample("sum", out, 0, 0.5f + left, right);
    sample("release midpoint", out, 1, 0.25f + left, right);
    sample("release end", out, 2, left, right);

    /* A synthetic bank effect parameter set: two-frame delay, feedback and stereo return. */
    check("aux config", S_SynthSetReverb(synth, 0, (MixerReverbTap){2, 0.5f, 0, 1, 0.5f}));
    check("unstable feedback refused", !S_SynthSetReverb(synth, 0, (MixerReverbTap){2, 1, 0, 1, 1}));
    const MixerWave impulse = {.pcm = body, .count = 1};
    check("impulse", S_SynthVoiceStart(a, &impulse, 1, 1, 0, 0, 0));
    S_SynthVoiceSetSend(a, 0.5f);
    S_SynthRender(synth, out, 5);
    sample("dry", out, 0, 0.5f, 0);
    sample("delay", out, 1, 0, 0);
    sample("wet return", out, 2, 0.25f, 0.125f);
    sample("feedback", out, 4, 0.125f, 0.0625f);
    S_SynthVoiceFree(a);
    check("slot reclaimed", S_SynthVoiceAlloc(synth) == a);
    S_SynthDestroy(synth);
    puts("mixer_voices ok");
    return 0;
}
