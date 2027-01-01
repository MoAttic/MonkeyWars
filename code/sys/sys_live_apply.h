/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The apply side of the live seam: reads the cvars of one domain and drives the platform calls that put the
 * values in force. The platform is a table of calls, so the real window, device and thread calls and a test double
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
    /** Sets the swap mode and the frame cap. */
    bool (*presentation)(void *user, const SysPresentation *want, SysPresentation *got, char *error, size_t capacity);
    /** Sets the picture brightness uniform from the 0 to 100 slider. */
    bool (*brightness)(void *user, int percent, char *error, size_t capacity);
    /** Sets the texture filter of the samplers. */
    bool (*texture_filter)(void *user, int mode, char *error, size_t capacity);
    /** Sets the OLED Care filter of the shown picture: 0 off, 1 gentle, 2 strong. */
    bool (*oled_care)(void *user, int mode, char *error, size_t capacity);
    /** Turns the CRT filter of the shown picture on or off. */
    bool (*crt)(void *user, bool on, char *error, size_t capacity);
    /** Makes the render targets with samples samples, 1 for off. */
    bool (*msaa)(void *user, unsigned samples, char *error, size_t capacity);
    /** Sets the frame's lights: the level mode, the weapon and prop switches, the shadow quality and the bump maps. */
    bool (*lighting)(void *user, int mode, bool weapon, bool prop, int shadow, bool bump, char *error, size_t capacity);
    /** Sets the distance fog level: 0 Off, 1 Original (linear fog), 2 Enhanced (range-matched haze). */
    void (*fog)(void *user, int level);
    /** Sets the combat particles level: 0 Original, 1 Enhanced (per-weapon smoke, wisps, dust and vapors). */
    void (*particles)(void *user, int level);
    /** Sets whether animated textures fade each image into the next. */
    void (*texture_interp)(void *user, bool on);
    /** Sets a field of view in degrees for one player, or for all when player is -1. Zero is the scene default. */
    void (*fov)(void *user, int player, int degrees);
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
