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

/** The spatial modes of s_spatial. */
enum {
    S_OUT_SPATIAL_OFF = 0,      /* the mixer's stereo as it is */
    S_OUT_SPATIAL_HRTF = 1,     /* a crossfeed of the far ear for headphones, needs a stereo device */
    S_OUT_SPATIAL_SURROUND = 2  /* stereo spread over the speakers of a 5.1 or 7.1 device */
};

/** What an open asks of the device. */
typedef struct S_OutSdlConfig {
    const char *device; /* a playback device name, or auto for the default device */
    int channels;       /* 0 for the device's own layout, else 1, 2, 6 or 8 that the device must open with */
    int spatial;        /* S_OUT_SPATIAL_* */
} S_OutSdlConfig;

/**
 * Opens a playback device in 16 bit at the given rate and starts it. The device must open with the layout asked for and
 * must suit the spatial mode, or the open is refused: nothing is swapped for another layout.
 * @param out Receives the device, null on failure.
 * @param sample_rate The stream rate in Hz.
 * @param config The device, layout and spatial mode.
 * @param pull The pull function.
 * @param context The pull context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_IO. S_OutSdlError then names the cause.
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
 * Reports the channels the device opened with.
 * @param device The device.
 * @return The channel count, 0 for no device.
 */
int S_OutSdlChannels(const S_OutSdl *device);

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
