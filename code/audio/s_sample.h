/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two buses of a mix, float to 16 bit sample conversion and the final stage of a stream.
 */
#ifndef S_SAMPLE_H
#define S_SAMPLE_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/audio.h"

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
 * The two buses of one mix. Headphones feed each ear the far channel of the game bus too, as a head does, and leave the
 * music as it was written.
 * @behavior Each holds interleaved stereo frames where 1.0 is full scale. Louder samples are welcome, since the limiter comes
 * after the sum of both.
 * @invariant The two never overlap.
 */
typedef struct S_Buses {
    float *game;  /* effects, voices and menu cues with their echo */
    float *music; /* songs with their echo */
} S_Buses;

/**
 * Adds one stereo bus to another.
 * @param bus Interleaved stereo frames, added to.
 * @param more As many frames.
 * @param frames The frame count.
 */
static inline void S_BusAdd(float *bus, const float *more, size_t frames)
{
    for (size_t i = 0; i < frames * 2u; i++)
        bus[i] += more[i];
}

/* The loudest sample of a stream, -1.5 dB. A recorder or a stream that packs the sound rebuilds waves up to 0.8 dB louder. */
constexpr int S_PEAK_16 = 27525;

/**
 * The end of one stream: the limiter over the whole mix, then the one conversion to 16 bit.
 * @behavior Remembers the gain of the limiter and counts what it touched.
 * @invariant S_FinalStageOpen comes first. One thread runs it.
 */
typedef struct S_FinalStage {
    MoTechAudioLimiter limiter;
    MoTechAudioStats stats;
} S_FinalStage;

/**
 * Starts the final stage of a stream.
 * @param stage The stage.
 * @param channels The channels of the stream.
 * @param sample_rate The stream rate in Hz.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for channels or a rate that the limiter refuses.
 */
[[nodiscard]] static inline int S_FinalStageOpen(S_FinalStage *stage, uint32_t channels, uint32_t sample_rate)
{
    *stage = (S_FinalStage){0};
    return motech_audio_limiter_init(&stage->limiter, channels, sample_rate);
}

/**
 * Limits a finished mix and turns it into 16 bit samples. A mix that never passes S_PEAK_16 keeps every sample.
 * @param stage The stage.
 * @param mix Interleaved samples where 1.0 is full scale and louder ones are welcome. They are overwritten.
 * @param out Receives as many samples.
 * @param frames The frame count.
 * @return The sample count or a negative MoTechStatus.
 */
[[nodiscard]] static inline int S_FinalStageRun(S_FinalStage *stage, float *mix, int16_t *out, size_t frames)
{
    const size_t samples = frames * stage->limiter.channels;
    /* the limiter halves each bus to make room for several, and this mix is the whole sum already. Its ceiling is fixed, so
     * the mix goes in louder by what it comes out quieter. */
    const float share = (float)S_PEAK_16 / 32768.0f / MOTECH_AUDIO_CEILING;
    for (size_t i = 0; i < samples; i++)
        mix[i] /= MOTECH_AUDIO_BUS_HEADROOM * share;
    const float *const bus = mix;
    const MoTechAudioMix sum = {.buses = &bus, .bus_count = 1, .out = mix, .frames = frames};
    const int limited = motech_audio_limit(&stage->limiter, &sum, &stage->stats);
    if (limited < 0)
        return limited;
    for (size_t i = 0; i < samples; i++)
        mix[i] *= share;
    return motech_audio_to_pcm16(mix, out, samples);
}

#endif
