/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXOUT_H
#define MIXOUT_H

#include <stdbool.h>
#include <stddef.h>

/* The layouts a playback device is opened in. MIXOUT_AUTO is a request, not a layout: the device's own channel count
 * picks one (mixout_layout_for_channels). */
typedef enum {
    MIXOUT_STEREO,
    MIXOUT_5_1,
    MIXOUT_7_1,
    MIXOUT_POSITIONAL,
    MIXOUT_MONO,
    MIXOUT_AUTO
} MixoutLayout;

typedef enum { MIXOUT_OK, MIXOUT_UNSUPPORTED, MIXOUT_INVALID, MIXOUT_DEVICE_ERROR } MixoutResult;

/* Where each channel of a layout sits, in the order the device takes the interleaved samples:
 * mono FC, stereo FL FR, 5.1 FL FR FC LFE RL RR, 7.1 FL FR FC LFE RL RR SL SR. */
typedef enum {
    MIXOUT_FRONT_LEFT,
    MIXOUT_FRONT_RIGHT,
    MIXOUT_FRONT_CENTER,
    MIXOUT_LFE,
    MIXOUT_REAR_LEFT,
    MIXOUT_REAR_RIGHT,
    MIXOUT_SIDE_LEFT,
    MIXOUT_SIDE_RIGHT
} MixoutChannel;

enum { MIXOUT_CHANNELS_MAX = 8 };

typedef struct {
    size_t count;
    MixoutChannel order[MIXOUT_CHANNELS_MAX];
} MixoutMapping;

/* Clear mapping on refusal. Frames are interleaved in the mapping's order. */
MixoutResult mixout_mapping(MixoutLayout layout, MixoutMapping *mapping);

/* The layout a speaker setup text names: auto, mono, stereo, 5.1 or 7.1 (case ignored). Unknown or NULL text is auto. */
MixoutLayout mixout_layout_parse(const char *text);
const char *mixout_layout_name(MixoutLayout layout);

/* The layout that suits a device with this many channels: 1 mono, 2 stereo, 6 or 7 5.1, 8 or more 7.1, else stereo. */
MixoutLayout mixout_layout_for_channels(int channels);

/* The spatial modes (s_spatial): off plays each channel on its own speaker, hrtf folds everything to two ears for
 * headphones, surround spreads the picture over every speaker of the layout. */
typedef enum { MIXOUT_SPATIAL_OFF, MIXOUT_SPATIAL_HRTF, MIXOUT_SPATIAL_SURROUND } MixoutSpatial;
MixoutSpatial mixout_spatial_parse(const char *text);
const char *mixout_spatial_name(MixoutSpatial spatial);

/* The playback device a saved name selects among the names the machine lists: the index of the exact match, or -1 for
 * the system default (an auto, empty or missing name, a device that is no longer plugged in, no names at all). */
int mixout_pick_device(const char *const *names, int count, const char *wanted);

/* The device invokes pull for complete float frames at rate Hz in the source layout. Pull fills the whole block and must be
 * safe on the device thread. Its context must remain valid until the device is closed. The device is opened in the output
 * layout: frames are routed from the source to it, and with spatial hrtf the output is the two ears of a stereo device.
 * device is the saved playback device name (NULL or "auto": the system default). */
typedef void (*MixoutPull)(void *context, float *frames, size_t count);
typedef struct {
    MixoutLayout layout;   /* what pull produces */
    int rate;
    MixoutPull pull;
    void *context;
    const char *device;    /* NULL or "auto": the system default */
    MixoutLayout output;   /* the device layout, MIXOUT_AUTO to follow the device; stereo when left zero */
    MixoutSpatial spatial;
} MixoutConfig;

#endif
