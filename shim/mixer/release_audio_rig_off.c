/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio capture (release_audio_rig.c) in a build with RAGE_DEBUG_SWITCHES off: none is ever asked for. */
#include "release_audio_rig.h"

int release_audio_rig_wanted(void) { return 0; }
int release_audio_rig_open(int rate)
{
    (void)rate;
    return 0;
}
void release_audio_rig_mixer(MixerSynth *mixer) { (void)mixer; }
int release_audio_rig_write(const float *pcm, size_t frames)
{
    (void)pcm; (void)frames;
    return 0;
}
int release_audio_rig_close(void) { return 1; }
