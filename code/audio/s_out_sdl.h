/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The SDL playback device. Its callback pulls the game bus and the music bus from the mixer on the audio thread,
 * shapes them for the speakers, limits their sum and hands it on in 16 bit.
 */
#ifndef S_OUT_SDL_H
#define S_OUT_SDL_H

#include <stddef.h>
#include <stdint.h>

#include "audio/s_sample.h"

/**
 * Fills both buses of a mix with the next frames.
 * @behavior Returns the frame count or a negative MoTechStatus.
 * @invariant The call is safe on the device thread.
 */
typedef int (*S_OutPullFn)(void *self, const S_Buses *out, size_t frames);

/**
 * An open playback device.
 * @behavior Runs the pull function from the SDL audio callback until it is closed.
 * @invariant The pull context outlives the device.
 */
typedef struct S_OutSdl S_OutSdl;

/** What an open asks of the device. */
typedef struct S_OutSdlConfig {
    const char *device; /* a playback device name, or auto for the default device */
    int channels;       /* 0 for the device's own layout, else 1, 2, 6 or 8 that the device must have at least */
    /* Spatial audio: the MoTech output stage, headphones for a stereo layout and surround for a 5.1 or 7.1 layout. Any
     * other layout refuses it. Headphones shape the game bus alone, surround spreads both buses over the speakers. */
    bool spatial;
    int frames; /* the device's buffer in sample frames, 0 for the system's own */
    bool muted; /* the stream starts at a gain of 0 */
    bool stopped; /* the stream is not started, so it never pulls: a host drives the clock of the mix */
} S_OutSdlConfig;

/**
 * Opens a playback device in 16 bit at the given rate and starts it, unless the config says stopped. The device must have the speakers of the layout
 * asked for and the layout must suit spatial audio, or the open is refused.
 * @param out Receives the device, null on failure.
 * @param sample_rate The stream rate in Hz.
 * @param config The device, layout, spatial audio and buffer.
 * @param pull The pull function.
 * @param context The pull context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_UNSUPPORTED for a layout or spatial audio the device cannot play,
 * or MOTECH_ERR_IO. S_OutSdlError then names the cause.
 */
[[nodiscard]] int S_OutSdlOpen(S_OutSdl **out, uint32_t sample_rate, const S_OutSdlConfig *config, S_OutPullFn pull,
                               void *context);

/** Most bytes of a playback device name. */
enum { S_OUT_DEVICE_NAME = 128 };

/**
 * Names the playback devices S_OutSdlOpen takes. Two devices of one name are listed once, since a name opens the first of
 * them. A name too long for the list, or with a double quote that would end the value on its config.cfg line, is left out.
 * @param names Receives the names.
 * @param capacity Names the caller has room for.
 * @return The names written, 0 while the audio is closed.
 */
int S_OutSdlDevices(char names[][S_OUT_DEVICE_NAME], int capacity);

/**
 * Reports the channels the system reported for the device before this open asked for a layout.
 * @param device The device.
 * @return The channel count, 0 for no device.
 */
int S_OutSdlNativeChannels(const S_OutSdl *device);

/**
 * Sets the gain of the whole stream. The voices keep playing under a gain of 0.
 * @param device The device.
 * @param gain 0 for silence, 1 for the mix as it is.
 * @return MOTECH_OK, MOTECH_ERR_INVALID with no device or MOTECH_ERR_IO.
 */
[[nodiscard]] int S_OutSdlSetGain(S_OutSdl *device, float gain);

/**
 * Stops the pulls of a device for good.
 * @behavior Returns once no callback runs, and none runs after it.
 * @invariant The caller is not the device thread.
 * @param device The device.
 * @return MOTECH_OK, MOTECH_ERR_INVALID with no device or MOTECH_ERR_IO.
 */
[[nodiscard]] int S_OutSdlStop(S_OutSdl *device);

/**
 * Closes the device and waits for the callback to end.
 * @param device The device, may be null.
 */
void S_OutSdlClose(S_OutSdl *device);

/**
 * Takes the first failure of the device since the last call. A failure leaves a moment of silence and no more: the next
 * callback pulls again.
 * @param device The device.
 * @return MOTECH_OK when every callback fed the device, MOTECH_ERR_INVALID with no device, or the negative status of the
 * pull function, the output stage or SDL.
 */
int S_OutSdlStatus(S_OutSdl *device);

/**
 * Names the last open failure.
 * @return A read only message, empty when nothing failed.
 */
const char *S_OutSdlError(void);

#endif
