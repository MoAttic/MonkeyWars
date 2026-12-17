/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "snd_public.h"
#include <math.h>
#include <string.h>

void S_Init(S_Mixer *mixer) {
    *mixer = (S_Mixer){0};
}
bool S_StartTone(S_Mixer *mixer, double frequency, float gain, double seconds) {
    if (!isfinite(frequency) || frequency <= 0 || frequency >= S_SAMPLE_RATE / 2.0 ||
        !isfinite(gain) || gain < 0 || gain > 1 || !isfinite(seconds) || seconds <= 0 ||
        seconds > 3600)
        return false;
    for (size_t i = 0; i < S_CHANNELS; ++i) {
        if (!mixer->channels[i].remaining) {
            mixer->channels[i] = (S_Channel){.frequency = frequency,
                                             .gain = gain,
                                             .remaining = (uint64_t)(seconds * S_SAMPLE_RATE)};
            return true;
        }
    }
    return false;
}
void S_Mix(S_Mixer *mixer, float *stereo, size_t frames) {
    const double tau = 6.2831853071795864769;
    memset(stereo, 0, frames * 2 * sizeof(*stereo));
    for (size_t c = 0; c < S_CHANNELS; ++c) {
        S_Channel *channel = &mixer->channels[c];
        for (size_t i = 0; i < frames && channel->remaining; ++i) {
            float sample = (float)sin(channel->phase * tau) * channel->gain;
            stereo[2 * i] += sample;
            stereo[2 * i + 1] += sample;
            channel->phase += channel->frequency / S_SAMPLE_RATE;
            if (channel->phase >= 1)
                channel->phase -= 1;
            --channel->remaining;
        }
    }
    for (size_t i = 0; i < frames * 2; ++i)
        stereo[i] = fmaxf(-1, fminf(1, stereo[i]));
}
