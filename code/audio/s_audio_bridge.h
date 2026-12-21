/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_AUDIO_BRIDGE_H
#define S_AUDIO_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float pitch;
    float gain;
    unsigned pan;
    float dry;
    float wet;
    uint64_t ramp_frames;
} ReleaseAudioVoiceParams;

void S_AudioMix(unsigned effect, float *dry, float *wet);

/* Translate the scalar voice controls at the release boundary. reference_rate
 * is the rate at which unity pitch consumed one source sample per output frame
 * on the original driver. The caller supplies the measured source rate if a
 * wave has an independently established native rate. */
bool S_AudioVoiceParams(ReleaseAudioVoiceParams *out, float pitch_ratio,
                                uint32_t reference_rate, uint32_t device_rate,
                                int16_t volume, uint8_t pan, uint8_t fx_mix,
                                int32_t ramp_us);

#endif
