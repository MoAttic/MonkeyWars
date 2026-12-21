/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_OUT_SDL_H
#define S_OUT_SDL_H

#include "s_out.h"
#include <stdint.h>

typedef struct MixoutSdl MixoutSdl;

enum { MIXOUT_DEVICES_MAX = 16, MIXOUT_DEVICE_NAME = 128 };

typedef struct {
    int count;
    char name[MIXOUT_DEVICES_MAX][MIXOUT_DEVICE_NAME];
} MixoutDeviceList;

/* Initialize and tear down SDL's audio subsystem for the lifetime of the audio runtime so device hotplug events keep
 * arriving while muted or between stream reopens. */
bool S_OutSdlInit(void);
void S_OutSdlQuit(void);

/* The playback devices the machine lists now (SDL_GetAudioPlaybackDevices and SDL_GetAudioDeviceName), at most
 * MIXOUT_DEVICES_MAX of them. MIXOUT_DEVICE_ERROR, with an empty list, when audio cannot start. */
MixoutResult S_OutSdlDevices(MixoutDeviceList *list);

/* True when the named playback device is currently listed by SDL (false for NULL, empty, or "auto"). */
bool S_OutSdlHasDevice(const char *name);

/* Open and start the playback device the config names, or the system default when it names none or the named device is
 * no longer there. Unsupported layouts refuse before opening a device. On failure *out is NULL. Serialize open, reopen
 * and close on the host control thread. Never close from the pull callback. */
MixoutResult S_OutSdlOpen(const MixoutConfig *config, MixoutSdl **out);

/* Close the open device and open it again with the new config (a different device, layout or spatial mode). When the
 * new config cannot be opened the old one is opened again and the refusal is returned, so the sound goes on. *device is
 * NULL only when nothing could be opened. */
MixoutResult S_OutSdlReopen(MixoutSdl **device, const MixoutConfig *config);

/* What the device runs now: the layout of its stream, whether the sound goes through the binaural spatializer, whether
 * it opened an explicitly named playback device rather than default fallback, and whether an SDL device ID belongs to
 * this stream. */
MixoutLayout S_OutSdlOutputLayout(const MixoutSdl *device);
bool S_OutSdlBinaural(const MixoutSdl *device);
bool S_OutSdlIsExplicit(const MixoutSdl *device);
bool S_OutSdlOwnsDevice(const MixoutSdl *device, uint32_t device_id);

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
bool S_OutSdlInfo(const MixoutSdl *device, MixoutSdlInfo *out);

/* Pause or resume playback and flush queued stream audio so background transitions leave no glitch. */
bool S_OutSdlPause(MixoutSdl *device, bool paused);

void S_OutSdlClose(MixoutSdl *device);

#endif
