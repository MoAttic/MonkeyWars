/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The SDL playback device. Its callback pulls 16 bit stereo frames from the mixer on the audio thread.
 */
#ifndef S_OUT_SDL_H
#define S_OUT_SDL_H

#include <stddef.h>
#include <stdint.h>

/**
 * Fills interleaved stereo frames, the shape of MoTechAudioApi mix_frames.
 * @behavior Returns the frame count or a negative MoTechStatus.
 * @invariant The call is safe on the device thread.
 */
typedef int (*S_OutPullFn)(void *self, int16_t *out, size_t frames);

/**
 * An open playback device.
 * @behavior Runs the pull function from the SDL audio callback until it is closed.
 * @invariant The pull context outlives the device.
 */
typedef struct S_OutSdl S_OutSdl;

/**
 * Opens the default playback device in 16 bit stereo at the given rate and starts it.
 * @param out Receives the device, null on failure.
 * @param sample_rate The stream rate in Hz.
 * @param pull The pull function.
 * @param context The pull context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_IO. S_OutSdlError then names the SDL cause.
 */
[[nodiscard]] int S_OutSdlOpen(S_OutSdl **out, uint32_t sample_rate, S_OutPullFn pull, void *context);

/**
 * Closes the device and waits for the callback to end.
 * @param device The device, may be null.
 */
void S_OutSdlClose(S_OutSdl *device);

/**
 * Reports the last pull result of the device.
 * @param device The device.
 * @return MOTECH_OK, or the negative status the pull function last returned. The device stops feeding after a failure.
 */
int S_OutSdlStatus(const S_OutSdl *device);

/**
 * Names the last open failure.
 * @return A read only message, empty when nothing failed.
 */
const char *S_OutSdlError(void);

#endif
