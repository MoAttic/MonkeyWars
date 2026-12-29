/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the 16 bit conversion, the output stage headroom, the low pass resampler and the pack voice cues.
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
    MoTechPcm pcm = {.samples = malloc(FRAMES * sizeof(int16_t)), .frames = FRAMES, .sample_rate = rate, .channels = 1};
    CHECK(pcm.samples != nullptr);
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
 * Runs the checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    CHECK(S_Sample16(0.4f) == 0 && S_Sample16(0.6f) == 1 && S_Sample16(-0.6f) == -1);
    CHECK(S_Sample16(32766.6f) == 32767 && S_Sample16(40000.0f) == 32767 && S_Sample16(-40000.0f) == -32768);
    CHECK(S_StageHeadroom(MOTECH_SPEAKERS_STEREO) == 1.0f);
    CHECK(S_StageHeadroom(MOTECH_SPEAKERS_HEADPHONES) * (0.78f + 0.3f) <= 1.000001f);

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
    return 0;
}
