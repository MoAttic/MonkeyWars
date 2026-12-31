/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the 16 bit conversion, the final stage, the low pass resampler and the pack voice cues.
 */
#include <math.h>
#include <stdlib.h>

#include "audio/s_cues.h"
#include "audio/s_resample.h"
#include "audio/s_sample.h"
#include "check.h"
#include "motech/status.h"

constexpr size_t FRAMES = 4410;

/**
 * Makes a mono sine.
 *
 * @param hertz The tone.
 * @param rate The sample rate.
 * @return The sound.
 */
static MoTechPcm tone(double hertz, uint32_t rate)
{
    int16_t *samples = malloc(FRAMES * sizeof *samples);
    CHECK(samples != nullptr);
    MoTechPcm pcm = {.samples = samples, .frames = FRAMES, .sample_rate = rate, .channels = 1};
    for (size_t i = 0; i < FRAMES; i++)
        pcm.samples[i] = (int16_t)lround(10000.0 * sin(2.0 * 3.14159265358979323846 * hertz * (double)i / rate));
    return pcm;
}

/** Gives the loudest sample away from the ends of a sound. */
static int peak(const MoTechPcm *pcm)
{
    int most = 0;
    for (size_t i = 100; i + 100 < pcm->frames; i++)
        most = abs(pcm->samples[i]) > most ? abs(pcm->samples[i]) : most;
    return most;
}

/**
 * The final stage keeps a mix under the ceiling to the bit, and turns every channel of a louder one down together, so the
 * wave keeps its shape and nothing is cut at full scale.
 */
static void check_final_stage(void)
{
    constexpr size_t COUNT = 441;
    S_FinalStage stage;
    CHECK(S_FinalStageOpen(&stage, 2, 0) == MOTECH_ERR_INVALID && S_FinalStageOpen(&stage, 9, 22050) == MOTECH_ERR_INVALID);
    CHECK(S_FinalStageOpen(&stage, 2, 22050) == MOTECH_OK);
    float mix[2 * COUNT];
    int16_t out[2 * COUNT];
    for (size_t i = 0; i < 2 * COUNT; i++)
        mix[i] = (float)((int)i * 61 - 27000) / 32768.0f;
    CHECK(S_FinalStageRun(&stage, mix, out, COUNT) == (int)(2 * COUNT));
    for (size_t i = 0; i < 2 * COUNT; i++)
        CHECK(out[i] == (int)i * 61 - 27000);
    CHECK(stage.stats.limiter_touches == 0);

    /* the crossfeed adds up to 1.08 of a full scale mix */
    for (size_t i = 0; i < COUNT; i++) {
        mix[2 * i] = 1.08f;
        mix[2 * i + 1] = -0.54f;
    }
    CHECK(S_FinalStageRun(&stage, mix, out, COUNT) == (int)(2 * COUNT));
    for (size_t i = 0; i < COUNT; i++)
        CHECK(out[2 * i] == S_PEAK_16 && abs(2 * out[2 * i + 1] + out[2 * i]) <= 1);
    CHECK(stage.stats.limiter_touches == COUNT && stage.stats.mix_clipped.channel[0] == 0);
    mix[0] = NAN;
    CHECK(S_FinalStageRun(&stage, mix, out, 1) == MOTECH_ERR_INVALID);
}

/**
 * Runs the checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    CHECK(S_Sample16(0.4f) == 0 && S_Sample16(0.6f) == 1 && S_Sample16(-0.6f) == -1);
    CHECK(S_Sample16(32766.6f) == 32767 && S_Sample16(40000.0f) == 32767 && S_Sample16(-40000.0f) == -32768);
    check_final_stage();

    CHECK(S_ResampleFrame(4410, 44100, 22050) == 2205 && S_ResampleFrame(3, 48000, 22050) == 1);

    MoTechPcm low = tone(1000.0, 44100);
    CHECK(S_ResampleDown(&low, 22050) == MOTECH_OK);
    CHECK(low.frames == FRAMES / 2 && low.sample_rate == 22050 && peak(&low) > 9800 && peak(&low) < 10200);
    motech_pcm_release(&low);

    /* a tone the new rate cannot hold is taken out: without the filter it would fold back at full strength */
    MoTechPcm high = tone(15000.0, 44100);
    CHECK(S_ResampleDown(&high, 22050) == MOTECH_OK);
    CHECK(peak(&high) < 100);
    CHECK(S_ResampleDown(&high, 22050) == MOTECH_ERR_INVALID);
    CHECK(S_ResampleDown(nullptr, 22050) == MOTECH_ERR_INVALID);
    motech_pcm_release(&high);

    CHECK(S_PackCueVoice(S_OWNER_CHARACTER, "pain") && S_PackCueVoice(S_OWNER_CHARACTER, "death"));
    CHECK(!S_PackCueVoice(S_OWNER_CHARACTER, "jump") && !S_PackCueVoice(S_OWNER_WEAPON, "pain"));
    CHECK(S_PackCueVoice(S_OWNER_CHARACTER, "enemy_spot") && !S_PackCueVoice(S_OWNER_CHARACTER, nullptr));
    CHECK(S_PackCueVoice(S_OWNER_CHARACTER, "quip") && !S_PackCueVoice(S_OWNER_WEAPON, "quip"));
    CHECK(S_PackCueVoice(S_OWNER_CHARACTER, "attack") && !S_PackCueVoice(S_OWNER_WEAPON, "attack"));
    CHECK(S_PackCueVoice(S_OWNER_CHARACTER, "select") && !S_PackCueVoice(S_OWNER_WEAPON, "select"));
    CHECK(!S_PackCueVoice(S_OWNER_CHARACTER, "gib") && !S_PackCueVoice(S_OWNER_CHARACTER, "footstep"));
    return 0;
}
