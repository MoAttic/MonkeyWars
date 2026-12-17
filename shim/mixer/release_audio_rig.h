/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio capture of the debug flavour (n64c_debug.h): in place of the device, the engine's output goes to a raw file a test
 * reads back. A build with RAGE_DEBUG_SWITCHES off links the empty stand-ins (release_audio_rig_off.c): no capture is ever
 * asked for, so the engine plays the same code with a device or silent. */
#ifndef RELEASE_AUDIO_RIG_H
#define RELEASE_AUDIO_RIG_H
#include "mixer_voice.h"
#include <stddef.h>

/* 1 when the switches ask for a capture (N64C_RELEASE_AUDIO_CAPTURE=<path>), else 0. */
int release_audio_rig_wanted(void);
/* Opens the capture at the given output rate. 1 when it is open, 0 when none was asked for and -1 when it cannot be opened. */
int release_audio_rig_open(int rate);
/* The engine's mixer once it is made: N64C_RELEASE_AUDIO_CAPTURE_FX=off leaves the effect's return out of the captured mix. */
void release_audio_rig_mixer(MixerSynth *mixer);
/* Appends frames stereo float frames as raw little-endian s16 at the rate it was opened with and flushes them, so a run that
 * ends through _Exit leaves every completed block. Answers 0 when a sample is not finite or the file cannot be written. */
int release_audio_rig_write(const float *pcm, size_t frames);
/* Closes the capture: 1 when it closed cleanly. */
int release_audio_rig_close(void);
#endif
