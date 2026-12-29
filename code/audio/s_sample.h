/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Float to 16 bit sample conversion and the room the output stage needs.
 */
#ifndef S_SAMPLE_H
#define S_SAMPLE_H

#include <math.h>
#include <stdint.h>

#include "motech/audio_spatial.h"

/**
 * Rounds a sample to the nearest 16 bit value and holds it inside the 16 bit range.
 * @param value The sample in 16 bit units.
 * @return The 16 bit sample.
 */
static inline int16_t S_Sample16(float value)
{
    if (value >= 32767.0f)
        return INT16_MAX;
    if (value <= -32768.0f)
        return INT16_MIN;
    return (int16_t)lroundf(value);
}

/**
 * Gives the gain the output stage's input takes so its own sum stays inside full scale. The headphone crossfeed of MoTech
 * adds a near ear share of 0.78 and a far ear share of 0.3. No speaker layout feeds a speaker more than full scale.
 * @param speakers The MoTechSpeakerLayout of the stage.
 * @return The input gain, at most 1.
 */
static inline float S_StageHeadroom(uint32_t speakers)
{
    return speakers == MOTECH_SPEAKERS_HEADPHONES ? 1.0f / 1.08f : 1.0f;
}

#endif
