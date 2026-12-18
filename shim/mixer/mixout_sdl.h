/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXOUT_SDL_H
#define MIXOUT_SDL_H

#include "mixout.h"
#include <stdint.h>

typedef struct MixoutSdl MixoutSdl;

enum { MIXOUT_DEVICES_MAX = 16, MIXOUT_DEVICE_NAME = 128 };

typedef struct {
    int count;
    char name[MIXOUT_DEVICES_MAX][MIXOUT_DEVICE_NAME];
} MixoutDeviceList;

/* Initialize and tear down SDL's audio subsystem for the lifetime of the audio runtime so device hotplug events keep
 * arriving while muted or between stream reopens. */
bool mixout_sdl_init(void);
void mixout_sdl_quit(void);

/* The playback devices the machine lists now (SDL_GetAudioPlaybackDevices and SDL_GetAudioDeviceName), at most
 * MIXOUT_DEVICES_MAX of them. MIXOUT_DEVICE_ERROR, with an empty list, when audio cannot start. */
MixoutResult mixout_sdl_devices(MixoutDeviceList *list);

/* True when the named playback device is currently listed by SDL (false for NULL, empty, or "auto"). */
bool mixout_sdl_has_device(const char *name);

/* Open and start the playback device the config names, or the system default when it names none or the named device is
 * no longer there. Unsupported layouts refuse before opening a device. On failure *out is NULL. Serialize open, reopen
 * and close on the host control thread. Never close from the pull callback. */
MixoutResult mixout_sdl_open(const MixoutConfig *config, MixoutSdl **out);

/* Close the open device and open it again with the new config (a different device, layout or spatial mode). When the
 * new config cannot be opened the old one is opened again and the refusal is returned, so the sound goes on. *device is
 * NULL only when nothing could be opened. */
MixoutResult mixout_sdl_reopen(MixoutSdl **device, const MixoutConfig *config);

/* What the device runs now: the layout of its stream, whether the sound goes through the binaural spatializer, whether
 * it opened an explicitly named playback device rather than default fallback, and whether an SDL device ID belongs to
 * this stream. */
MixoutLayout mixout_sdl_output_layout(const MixoutSdl *device);
bool mixout_sdl_binaural(const MixoutSdl *device);
bool mixout_sdl_is_explicit(const MixoutSdl *device);
bool mixout_sdl_owns_device(const MixoutSdl *device, uint32_t device_id);

typedef struct {
    char device_name[MIXOUT_DEVICE_NAME];
    int sample_rate;   /* the rate the mixer makes and the stream was opened at */
    int device_rate;   /* the rate the sound server's device runs, 0 when SDL does not say */
    char driver[48];   /* SDL's audio driver (pipewire, pulseaudio, wasapi, ...) */
    int channels;
    MixoutLayout layout;
    MixoutSpatial spatial;
    bool binaural;
    bool paused;
    bool fallback;
} MixoutSdlInfo;
bool mixout_sdl_info(const MixoutSdl *device, MixoutSdlInfo *out);

/* Pause or resume playback and flush queued stream audio so background transitions leave no glitch. */
bool mixout_sdl_pause(MixoutSdl *device, bool paused);

void mixout_sdl_close(MixoutSdl *device);

#endif
