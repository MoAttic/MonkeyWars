/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "release_audio_bridge.h"

#include <float.h>
#include <math.h>

void release_audio_mix(unsigned effect, float *dry, float *wet)
{
    const float angle = effect * (1.57079632679f / 127);
    *dry = effect >= 127 ? 0 : cosf(angle);
    *wet = effect >= 127 ? 1 : sinf(angle);
}

bool release_audio_voice_params(ReleaseAudioVoiceParams *out, float pitch_ratio,
                                uint32_t reference_rate, uint32_t device_rate,
                                int16_t volume, uint8_t pan, uint8_t fx_mix,
                                int32_t ramp_us)
{
    if (!out || !reference_rate || !device_rate || !isfinite(pitch_ratio) || pitch_ratio <= 0)
        return false;

    const double scaled_pitch = (double)pitch_ratio * reference_rate / device_rate;
    if (scaled_pitch > FLT_MAX || (float)scaled_pitch == 0)
        return false;

    const uint64_t ramp = ramp_us > 0 ? (uint64_t)ramp_us * device_rate : 0;
    const int32_t squared_volume = ((int32_t)volume * volume) >> 15;
    *out = (ReleaseAudioVoiceParams){
        .pitch = (float)scaled_pitch,
        .gain = (float)squared_volume / 32768,
        .pan = pan > 127 ? 127 : pan,
        .ramp_frames = (ramp + 999999) / 1000000,
    };
    release_audio_mix(fx_mix, &out->dry, &out->wet);
    return true;
}
