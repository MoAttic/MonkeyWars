/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SND_PUBLIC_H
#define SND_PUBLIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* S_SAMPLE_RATE is the rate this tone mixer makes and the rate Sys_AudioOpen asks the device for. It is not the rate the
 * sound server runs: the open logs the stream rate and the hardware rate side by side (audio_dsp.h Audio_FormatOpen), so
 * a log never names one for the other. The native game mixer keeps its own rate (code/audio). */
enum { S_CHANNELS = 16, S_SAMPLE_RATE = 48000 };
typedef struct {
    double phase, frequency;
    float gain;
    uint64_t remaining;
} S_Channel;
typedef struct {
    S_Channel channels[S_CHANNELS];
} S_Mixer;
void S_Init(S_Mixer *mixer);
bool S_StartTone(S_Mixer *mixer, double frequency, float gain, double seconds);
void S_Mix(S_Mixer *mixer, float *stereo, size_t frames);
#endif
