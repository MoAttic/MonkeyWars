/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The apply side of the live seam: reads the cvars of one domain and drives the platform calls that put the
 * values in force. The platform is a table of calls, so the real window, device, thread and audio calls and a test double
 * answer the same way. Every call that refuses fills the exact cause, and the first refusal ends the domain.
 */
#ifndef SYS_LIVE_APPLY_H
#define SYS_LIVE_APPLY_H

#include <stdbool.h>
#include <stddef.h>

#include "sys_frame.h"
#include "sys_live.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The speaker layouts of s_channels. Zero asks the device for its own layout. */
typedef enum SysLiveChannels {
    SYS_LIVE_CHANNELS_AUTO = 0,
    SYS_LIVE_CHANNELS_MONO = 1,
    SYS_LIVE_CHANNELS_STEREO = 2,
    SYS_LIVE_CHANNELS_5_1 = 6,
    SYS_LIVE_CHANNELS_7_1 = 8
} SysLiveChannels;

/** The values of s_spatial. */
typedef enum SysLiveSpatial {
    SYS_LIVE_SPATIAL_OFF = 0,
    SYS_LIVE_SPATIAL_HRTF = 1,
    SYS_LIVE_SPATIAL_SURROUND = 2
} SysLiveSpatial;

/** The audio output the three s_ cvars describe. */
typedef struct SysLiveAudio {
    const char *device; /* a device name or auto */
    int channels;       /* SysLiveChannels */
    int spatial;        /* SysLiveSpatial */
} SysLiveAudio;

/**
 * The platform calls the apply side drives. A false answer is a refusal and carries the exact cause in error. A refusing
 * call leaves the live state it owns as it was. Every member is required.
 */
typedef struct SysLivePlatform {
    void *user;
    /** Switches the render thread (smp) and the worker pool size, draining in flight work first. */
    bool (*threading)(void *user, int workers, bool smp, char *error, size_t capacity);
    /** Drains the GPU, swaps the device on the existing window and keeps the old one when refused. */
    bool (*backend)(void *user, const char *renderer, const char *adapter, char *error, size_t capacity);
    /** Moves the fullscreen and borderless target to a monitor. */
    bool (*monitor)(void *user, unsigned monitor, char *error, size_t capacity);
    /** Sets the window mode, size and render scale in place. */
    bool (*display)(void *user, const SysDisplay *want, SysDisplay *got, char *error, size_t capacity);
    /** Sets the render scale filter: true smooth, false hard pixels. */
    void (*scale_smooth)(void *user, bool smooth);
    /** Sets the swap mode and the frame cap. */
    bool (*presentation)(void *user, const SysPresentation *want, SysPresentation *got, char *error, size_t capacity);
    /** Sets the picture brightness uniform from the 0 to 100 slider. */
    bool (*brightness)(void *user, int percent, char *error, size_t capacity);
    /** Sets the texture filter of the samplers. */
    bool (*texture_filter)(void *user, int mode, char *error, size_t capacity);
    /** Makes the render targets with samples samples, 1 for off. */
    bool (*msaa)(void *user, unsigned samples, char *error, size_t capacity);
    /** Sets the frame's lights: the level mode, the weapon and prop switches, the shadow quality and the bump maps. */
    void (*lighting)(void *user, int mode, bool weapon, bool prop, int shadow, bool bump);
    /** Sets the distance fog level: 0 Off, 1 On (the cartridge's linear fog), 2 Volumetric. */
    void (*fog)(void *user, int level);
    /** Sets a field of view in degrees for one player, or for all when player is -1. Zero is the scene default. */
    void (*fov)(void *user, int player, int degrees);
    /** Reconfigures the audio stream and keeps the mixer, the music and the volumes. */
    bool (*audio)(void *user, const SysLiveAudio *want, char *error, size_t capacity);
    /** Remounts the packs, overrides and the mod and flushes the UI, font, texture, model and audio caches. */
    bool (*mods)(void *user, const char *fs_game, char *error, size_t capacity);
    /** Marks the texture table of the renderer plugin dirty so every active texture uploads again on the next frame. */
    void (*textures_dirty)(void *user);
} SysLivePlatform;

/**
 * Reads the display cvars into a display.
 * @param cvars Registry that holds them.
 * @param out Receives the display.
 * @return True when every cvar is registered.
 */
[[nodiscard]] bool SysLive_ReadDisplay(const MoTechCvarRegistry *cvars, SysDisplay *out);

/**
 * Reads the presentation cvars into a presentation.
 * @param cvars Registry that holds them.
 * @param out Receives the presentation.
 * @return True when every cvar is registered and holds a valid value.
 */
[[nodiscard]] bool SysLive_ReadPresentation(const MoTechCvarRegistry *cvars, SysPresentation *out);

/**
 * Reads the audio cvars into an audio output.
 * @param cvars Registry that holds them.
 * @param out Receives the output, whose device text points into the cvar.
 * @return True when every cvar is registered and holds a known value.
 */
[[nodiscard]] bool SysLive_ReadAudio(const MoTechCvarRegistry *cvars, SysLiveAudio *out);

/**
 * Applies one domain from the cvars through the platform. This is the SysLiveApplyFn of the real seam, with the
 * SysLivePlatform as its user.
 * @param user The SysLivePlatform.
 * @param domain The domain.
 * @param cvars Registry that holds the settings.
 * @param error Receives the exact refusal.
 * @param capacity Size of the error buffer.
 * @return True when the domain is in force.
 */
[[nodiscard]] bool SysLive_Apply(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error,
                                 size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
