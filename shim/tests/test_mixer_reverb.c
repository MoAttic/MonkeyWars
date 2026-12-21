/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_synth.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

#define Q15(n) ((n) / 32768.0f)

/* Parameter facts for us-rev1 custom FX type 6, not a captured impulse. */
static const MixerReverbSection game_fx[] = {
    {160, 944, Q15(9830), Q15(-9830), Q15(2815), Q15(16383)},
    {416, 768, Q15(13107), Q15(-13107), 0, 0},
    {784, 912, Q15(19660), Q15(-19660), 0, 0},
    {1664, 2864, Q15(13107), Q15(-13107), Q15(2719), Q15(16383)},
    {1984, 2496, Q15(14107), Q15(-14107), 0, 0},
    {64, 4592, Q15(19384), 0, Q15(20479), Q15(21759)},
};

static MixerReverb *effect(void)
{
    return S_ReverbCreate(4800, game_fx, sizeof game_fx / sizeof game_fx[0]);
}

static void expect(float received, float expected, const char *why)
{
    Test_Check(fabsf(received - expected) < 0.000001f, why);
}

int main(void)
{
    const MixerReverbSection invalid = {2, 1, 0, 0, 0, 0};
    Test_Check(S_ReverbCreate(4800, &invalid, 1) == NULL, "invalid section geometry");
    MixerReverb *reverb = effect();
    Test_Check(reverb != NULL, "effect allocation");
    const float first = Q15(-9830) * (1 - Q15(16383)) * Q15(2815);
    for (size_t frame = 0; frame <= 9600; ++frame) {
        float wet = S_ReverbSample(reverb, frame == 0 ? 1 : 0);
        Test_Check(isfinite(wet), "finite feedback through ring wraps");
        if (frame < 160) expect(wet, 0, "silence up to first feed-forward");
        if (frame == 160) expect(wet, first, "first feed-forward");
        if (frame == 161) expect(wet, first * Q15(16383), "lowpass continuation");
        if (frame == 464) expect(wet, 0.009381166f, "first shared-line cross-section return");
        if (frame == 944) expect(wet, 0.021016071f, "feedback return");
        if (frame == 2864) expect(wet, 0.006360022f, "later return");
        if (frame == 4592) expect(wet, 0.017470461f, "long comb return");
    }
    S_ReverbDestroy(reverb);

    MixerSynth *synth = S_SynthCreate(1, 0, 0);
    reverb = effect();
    Test_Check(synth && reverb, "synth and effect");
    S_SynthUseSections(synth, reverb);
    MixerVoice *voice = S_SynthVoiceAlloc(synth);
    int16_t pcm[] = {16384};
    const MixerWave wave = {.pcm = pcm, .count = 1};
    Test_Check(voice && S_SynthVoiceStart(voice, &wave, 1, 1, 0, 1, 0), "left impulse send");
    S_SynthVoiceSetMix(voice, 0, 1);
    float out[322];
    S_SynthRender(synth, out, 161);
    expect(out[0], 0, "native dry muted");
    expect(out[320], first * 0.5f * 0.70710678118f, "native wet return");
    expect(out[321], out[320], "mono return to both channels");
    S_SynthDestroy(synth);

    /* A muted effect still runs but its return stays out of the mix: the dry voices alone, as the capture beside the wet one. */
    synth = S_SynthCreate(1, 0, 0);
    reverb = effect();
    Test_Check(synth && reverb, "synth and effect to mute");
    S_SynthUseSections(synth, reverb);
    S_SynthMuteEffect(synth, true);
    voice = S_SynthVoiceAlloc(synth);
    Test_Check(voice && S_SynthVoiceStart(voice, &wave, 1, 1, 0, 1, 0), "impulse into the muted effect");
    S_SynthVoiceSetMix(voice, 1, 1);
    S_SynthRender(synth, out, 161);
    Test_Check(fabsf(out[0]) > 0.1f, "dry still plays with the effect muted");
    expect(out[320], 0, "muted effect returns nothing");
    expect(out[321], 0, "muted effect returns nothing to the right");
    S_SynthDestroy(synth);

    /* The block alFxNew reads: the count and the length come from it, the six sections of the game are one case of it. */
    char why[160];
    int32_t block[2 + 6 * 8] = {6, 4800};
    for (size_t i = 0; i < 6; ++i) {
        int32_t *s = block + 2 + 8 * i;
        s[0] = game_fx[i].input_delay; s[1] = game_fx[i].output_delay;
        s[2] = (int32_t)lroundf(game_fx[i].feedback * 32768); s[3] = (int32_t)lroundf(game_fx[i].feed_forward * 32768);
        s[4] = (int32_t)lroundf(game_fx[i].gain * 32768); s[7] = (int32_t)lroundf(game_fx[i].lowpass * 32768);
    }
    reverb = S_ReverbFromBlock(block, why, sizeof why);
    Test_Check(reverb != NULL, "the game's block is taken");
    MixerReverb *direct = effect();
    for (size_t frame = 0; frame <= 4600; ++frame) {
        const float send = frame == 0 ? 1 : 0;
        const float a = S_ReverbSample(reverb, send), b = S_ReverbSample(direct, send);
        if (fabsf(a - b) > 0.0001f) Test_Check(false, "the block plays as its sections do");
    }
    S_ReverbDestroy(reverb);
    S_ReverbDestroy(direct);

    int32_t small[2 + 2 * 8] = {2, 800, 0, 200, 16384, 0, 32767, 0, 0, 0, 20, 300, 4000, 0, 0, 0, 0, 0};
    reverb = S_ReverbFromBlock(small, why, sizeof why);
    Test_Check(reverb != NULL, "two sections over another length");
    S_ReverbDestroy(reverb);

    int32_t chorus[2 + 8] = {1, 800, 0, 200, 16384, 0, 32767, 7600, 700, 0};
    Test_Check(!S_ReverbFromBlock(chorus, why, sizeof why) && strstr(why, "section 0 is a chorus"),
               "a chorus section is refused by name");
    int32_t negative[2 + 8] = {1, 800, -1, 200, 16384, 0, 0, 0, 0, 0};
    Test_Check(!S_ReverbFromBlock(negative, why, sizeof why) && strstr(why, "negative delay"),
               "a negative delay is refused by name");
    int32_t outside[2 + 8] = {1, 100, 0, 200, 16384, 0, 0, 0, 0, 0};
    Test_Check(!S_ReverbFromBlock(outside, why, sizeof why) && strstr(why, "not a stable delay network"),
               "a delay beyond the line is refused");
    int32_t none[2] = {0, 800};
    Test_Check(!S_ReverbFromBlock(none, why, sizeof why) && strstr(why, "0 sections"), "no section is refused");
    Test_Check(!S_ReverbFromBlock(NULL, why, sizeof why), "no block is refused");
    puts("mixer_reverb ok");
}
