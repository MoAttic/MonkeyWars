/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Low pass resampling of a decoded sound to a lower rate, run once when the sound is loaded.
 */
#ifndef S_RESAMPLE_H
#define S_RESAMPLE_H

#include <stddef.h>
#include <stdint.h>

#include "motech/audio.h"

/**
 * Gives the frame of the lower rate that stands for a frame of the higher one.
 * @param frame A frame count or place at the rate from.
 * @param from The rate of the frame, above 0.
 * @param to The rate asked for.
 * @return The place at the rate to, rounded down.
 */
size_t S_ResampleFrame(size_t frame, uint32_t from, uint32_t to);

/**
 * Replaces a sound by itself at a lower rate. A windowed sinc takes out what the new rate cannot hold before the samples
 * are dropped, so nothing folds back as an alias.
 * @param pcm A sound of motech_audio_wav_load, its samples replaced on success.
 * @param rate The new rate, above 0 and under the rate of the sound.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null or empty sound or a rate that is not lower, or MOTECH_ERR_NOMEM. The
 * sound is unchanged on failure.
 */
[[nodiscard]] int S_ResampleDown(MoTechPcm *pcm, uint32_t rate);

#endif
