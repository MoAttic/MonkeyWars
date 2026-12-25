/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_live_apply.h"

#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "sys_cvars.h"

/**
 * Writes a refusal as the cvar settings that were asked, a colon and the cause the platform gave.
 *
 * @param error Receives the text.
 * @param capacity Size of the buffer.
 * @param what The settings that were asked.
 * @param cause The platform's text, empty when it gave none.
 * @return Always false, so a caller can return it.
 */
static bool refuse(char *error, size_t capacity, const char *what, const char *cause) {
    (void)snprintf(error, capacity, "%s: %s", what, cause[0] ? cause : "the platform refused without a reason");
    return false;
}

/**
 * Reads the display cvars into a display.
 *
 * @param cvars Registry that holds them.
 * @param out Receives the display.
 * @return True when every cvar is registered and the window size is positive on both sides or 0 on both (automatic).
 */
bool SysLive_ReadDisplay(const MoTechCvarRegistry *cvars, SysDisplay *out) {
    int width, height, mode, scale, aspect;
    if (!cvars || !out || Sys_CvarInt(cvars, SYS_CVAR_WINDOW_WIDTH, &width) ||
        Sys_CvarInt(cvars, SYS_CVAR_WINDOW_HEIGHT, &height) || Sys_CvarInt(cvars, SYS_CVAR_FULLSCREEN, &mode) ||
        Sys_CvarInt(cvars, SYS_CVAR_RENDER_SCALE, &scale) || Sys_CvarInt(cvars, SYS_CVAR_ASPECT_RATIO, &aspect) ||
        width < 0 || height < 0 || (width == 0) != (height == 0))
        return false;
    *out = (SysDisplay){.width = (unsigned)width,
                        .height = (unsigned)height,
                        .mode = mode,
                        .render_scale = scale,
                        .aspect_ratio = aspect};
    return true;
}

/**
 * Reads the presentation cvars into a presentation.
 *
 * @param cvars Registry that holds them.
 * @param out Receives the presentation.
 * @return True when every cvar is registered and holds a valid value.
 */
bool SysLive_ReadPresentation(const MoTechCvarRegistry *cvars, SysPresentation *out) {
    if (!cvars || !out)
        return false;
    int unlock, vsync, vrr;
    const char *cap = Sys_CvarText(cvars, SYS_CVAR_FPS_CAP);
    unsigned hz;
    if (!cap || Sys_CvarInt(cvars, SYS_CVAR_FPS_UNLOCK, &unlock) || Sys_CvarInt(cvars, SYS_CVAR_VSYNC, &vsync) ||
        Sys_CvarInt(cvars, SYS_CVAR_VRR, &vrr) || !Sys_FpsCapParse(cap, &hz))
        return false;
    *out = (SysPresentation){.unlock = unlock != 0,
                             .vsync = vsync != 0,
                             .vrr = vrr != 0,
                             .cap_policy = !strcmp(cap, "auto") ? SYS_CAP_AUTO : hz ? SYS_CAP_FIXED : SYS_CAP_MAX,
                             .cap_hz = hz};
    return true;
}

/**
 * Reads the audio cvars into an audio output.
 *
 * @param cvars Registry that holds them.
 * @param out Receives the output.
 * @return True when every cvar is registered and holds a known value.
 */
bool SysLive_ReadAudio(const MoTechCvarRegistry *cvars, SysLiveAudio *out) {
    if (!cvars || !out)
        return false;
    const char *device = Sys_CvarText(cvars, SYS_CVAR_AUDIO_DEVICE);
    const char *channels = Sys_CvarText(cvars, SYS_CVAR_AUDIO_CHANNELS);
    const char *spatial = Sys_CvarText(cvars, SYS_CVAR_AUDIO_SPATIAL);
    if (!device || !channels || !spatial)
        return false;
    static const struct {
        const char *text;
        int value;
    } layouts[] = {{"auto", SYS_LIVE_CHANNELS_AUTO}, {"mono", SYS_LIVE_CHANNELS_MONO}, {"stereo", SYS_LIVE_CHANNELS_STEREO},
                   {"5.1", SYS_LIVE_CHANNELS_5_1},   {"7.1", SYS_LIVE_CHANNELS_7_1}};
    static const struct {
        const char *text;
        int value;
    } modes[] = {{"off", SYS_LIVE_SPATIAL_OFF}, {"hrtf", SYS_LIVE_SPATIAL_HRTF}, {"surround", SYS_LIVE_SPATIAL_SURROUND}};
    int layout = -1, mode = -1;
    for (size_t i = 0; i < sizeof layouts / sizeof *layouts; ++i)
        if (!strcmp(layouts[i].text, channels))
            layout = layouts[i].value;
    for (size_t i = 0; i < sizeof modes / sizeof *modes; ++i)
        if (!strcmp(modes[i].text, spatial))
            mode = modes[i].value;
    if (layout < 0 || mode < 0)
        return false;
    *out = (SysLiveAudio){.device = device, .channels = layout, .spatial = mode};
    return true;
}

/**
 * Applies the threading domain: the render thread and the worker pool.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when both are in force.
 */
static bool apply_threading(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                            size_t capacity) {
    int workers, smp;
    if (Sys_CvarInt(cvars, SYS_CVAR_WORKER_THREADS, &workers) || Sys_CvarInt(cvars, SYS_CVAR_SMP, &smp))
        return refuse(error, capacity, "threading", "a threading cvar is not registered");
    char cause[SYS_LIVE_ERROR] = "";
    if (platform->threading(platform->user, workers, smp != 0, cause, sizeof cause))
        return true;
    char what[96];
    (void)snprintf(what, sizeof what, "%s %d and %s %d", SYS_CVAR_SMP, smp, SYS_CVAR_WORKER_THREADS, workers);
    return refuse(error, capacity, what, cause);
}

/**
 * Applies the renderer backend domain, then marks the texture table dirty so the textures upload on the new device.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when the backend is in force.
 */
static bool apply_backend(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                          size_t capacity) {
    const char *renderer = Sys_CvarText(cvars, SYS_CVAR_RENDERER);
    const char *adapter = Sys_CvarText(cvars, SYS_CVAR_ADAPTER);
    if (!renderer || !adapter)
        return refuse(error, capacity, "renderer backend", "a backend cvar is not registered");
    char cause[SYS_LIVE_ERROR] = "";
    const bool ok = platform->backend(platform->user, renderer, adapter, cause, sizeof cause);
    /* A refused swap that made the old device again also starts with empty textures. */
    platform->textures_dirty(platform->user);
    if (ok)
        return true;
    char what[160];
    (void)snprintf(what, sizeof what, "%s %s and %s %s", SYS_CVAR_RENDERER, renderer, SYS_CVAR_ADAPTER, adapter);
    return refuse(error, capacity, what, cause);
}

/**
 * Applies the display domain: the monitor, the window mode, the size, the render scale and its filter.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when the display is in force.
 */
static bool apply_display(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                          size_t capacity) {
    SysDisplay want, got;
    int monitor, smooth;
    if (!SysLive_ReadDisplay(cvars, &want) || Sys_CvarInt(cvars, SYS_CVAR_DISPLAY, &monitor) ||
        Sys_CvarInt(cvars, "r_renderScaleSmooth", &smooth))
        return refuse(error, capacity, "display", "a display cvar is missing or holds an invalid value");
    char cause[SYS_LIVE_ERROR] = "";
    char what[128];
    if (!platform->monitor(platform->user, (unsigned)monitor, cause, sizeof cause)) {
        (void)snprintf(what, sizeof what, "%s %d", SYS_CVAR_DISPLAY, monitor);
        return refuse(error, capacity, what, cause);
    }
    if (!platform->display(platform->user, &want, &got, cause, sizeof cause)) {
        (void)snprintf(what, sizeof what, "display %s %ux%u scale %d", want.mode == 0 ? "windowed"
                                                                      : want.mode == 1 ? "borderless"
                                                                                       : "fullscreen",
                       want.width, want.height, want.render_scale);
        return refuse(error, capacity, what, cause);
    }
    platform->scale_smooth(platform->user, smooth != 0);
    return true;
}

/**
 * Applies the presentation domain: the swap mode and the frame cap.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when the presentation is in force.
 */
static bool apply_presentation(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                               size_t capacity) {
    SysPresentation want, got;
    if (!SysLive_ReadPresentation(cvars, &want))
        return refuse(error, capacity, "presentation", "a presentation cvar is missing or holds an invalid value");
    char cause[SYS_LIVE_ERROR] = "";
    if (platform->presentation(platform->user, &want, &got, cause, sizeof cause))
        return true;
    char what[96];
    (void)snprintf(what, sizeof what, "%s %d, %s %d, %s %d", SYS_CVAR_VSYNC, want.vsync, SYS_CVAR_VRR, want.vrr,
             SYS_CVAR_FPS_CAP, want.cap_policy);
    return refuse(error, capacity, what, cause);
}

/**
 * Applies the graphics domain: the MSAA render targets, the sampler filter and the brightness, light and field of view
 * uniforms. The MSAA level comes first, since it is the one a device refuses.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when every graphics setting is in force.
 */
static bool apply_graphics(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                           size_t capacity) {
    int brightness, filter, msaa, weapon, prop, mode, shadow, bump, fov, fog;
    int player_fov[COM_SEAT_MAX];
    static const char *const player_names[] = {"r_fov1", "r_fov2", "r_fov3", "r_fov4",
                                               "r_fov5", "r_fov6", "r_fov7", "r_fov8"};
    static_assert(sizeof player_names / sizeof *player_names == COM_SEAT_MAX, "one field of view cvar per seat");
    if (Sys_CvarInt(cvars, "r_brightness", &brightness) || Sys_CvarInt(cvars, "r_textureFilter", &filter) ||
        Sys_CvarInt(cvars, "r_msaa", &msaa) || Sys_CvarInt(cvars, "r_levelDynamicLighting", &mode) ||
        Sys_CvarInt(cvars, "r_weaponDynamicLighting", &weapon) ||
        Sys_CvarInt(cvars, "r_propDynamicLighting", &prop) || Sys_CvarInt(cvars, "r_shadowQuality", &shadow) ||
        Sys_CvarInt(cvars, "r_bumpMaps", &bump) ||
        Sys_CvarInt(cvars, "r_fov", &fov) || Sys_CvarInt(cvars, "r_fog", &fog))
        return refuse(error, capacity, "graphics", "a graphics cvar is not registered");
    for (int player = 0; player < COM_SEAT_MAX; ++player)
        if (Sys_CvarInt(cvars, player_names[player], &player_fov[player]))
            return refuse(error, capacity, "graphics", "a field of view cvar is not registered");
    char cause[SYS_LIVE_ERROR] = "";
    char what[64];
    if (!platform->msaa(platform->user, msaa <= 1 ? 1u : (unsigned)msaa, cause, sizeof cause)) {
        (void)snprintf(what, sizeof what, "r_msaa %d", msaa);
        return refuse(error, capacity, what, cause);
    }
    if (!platform->texture_filter(platform->user, filter, cause, sizeof cause)) {
        (void)snprintf(what, sizeof what, "r_textureFilter %d", filter);
        return refuse(error, capacity, what, cause);
    }
    if (!platform->brightness(platform->user, brightness, cause, sizeof cause)) {
        (void)snprintf(what, sizeof what, "r_brightness %d", brightness);
        return refuse(error, capacity, what, cause);
    }
    platform->lighting(platform->user, mode, weapon != 0, prop != 0, shadow, bump != 0);
    platform->fog(platform->user, fog);
    platform->fov(platform->user, -1, fov);
    for (int player = 0; player < COM_SEAT_MAX; ++player)
        if (player_fov[player])
            platform->fov(platform->user, player, player_fov[player]);
    return true;
}

/**
 * Applies the audio domain: the playback device, the speaker layout and the spatial mode.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when the stream is in force.
 */
static bool apply_audio(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                        size_t capacity) {
    SysLiveAudio want;
    if (!SysLive_ReadAudio(cvars, &want))
        return refuse(error, capacity, "audio", "an audio cvar is missing or holds an unknown value");
    char cause[SYS_LIVE_ERROR] = "";
    if (platform->audio(platform->user, &want, cause, sizeof cause))
        return true;
    char what[SYS_LIVE_TEXT + 64];
    (void)snprintf(what, sizeof what, "%s %s, %s %s, %s %s", SYS_CVAR_AUDIO_DEVICE, want.device, SYS_CVAR_AUDIO_CHANNELS,
             Sys_CvarText(cvars, SYS_CVAR_AUDIO_CHANNELS), SYS_CVAR_AUDIO_SPATIAL,
             Sys_CvarText(cvars, SYS_CVAR_AUDIO_SPATIAL));
    return refuse(error, capacity, what, cause);
}

/**
 * Applies the VFS and mods domain, then marks the texture table dirty since the textures may differ.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when the mounts are in force.
 */
static bool apply_mods(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                       size_t capacity) {
    const char *game = Sys_CvarText(cvars, SYS_CVAR_FS_GAME);
    if (!game)
        return refuse(error, capacity, "fs_game", "the cvar is not registered");
    char cause[SYS_LIVE_ERROR] = "";
    if (!platform->mods(platform->user, game, cause, sizeof cause)) {
        char what[SYS_LIVE_TEXT + 16];
        (void)snprintf(what, sizeof what, "fs_game %s", game[0] ? game : "(base game)");
        return refuse(error, capacity, what, cause);
    }
    platform->textures_dirty(platform->user);
    return true;
}

/**
 * Applies one domain from the cvars through the platform.
 *
 * @param user The SysLivePlatform.
 * @param domain The domain.
 * @param cvars Registry that holds the settings.
 * @param error Receives the exact refusal.
 * @param capacity Size of the error buffer.
 * @return True when the domain is in force.
 */
bool SysLive_Apply(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error, size_t capacity) {
    const SysLivePlatform *platform = user;
    if (!platform || !cvars)
        return refuse(error, capacity, "live apply", "no platform or cvar registry");
    switch (domain) {
    case SYS_LIVE_THREADING:
        return apply_threading(platform, cvars, error, capacity);
    case SYS_LIVE_BACKEND:
        return apply_backend(platform, cvars, error, capacity);
    case SYS_LIVE_DISPLAY:
        return apply_display(platform, cvars, error, capacity);
    case SYS_LIVE_PRESENTATION:
        return apply_presentation(platform, cvars, error, capacity);
    case SYS_LIVE_GRAPHICS:
        return apply_graphics(platform, cvars, error, capacity);
    case SYS_LIVE_AUDIO:
        return apply_audio(platform, cvars, error, capacity);
    case SYS_LIVE_VFS_MODS:
        return apply_mods(platform, cvars, error, capacity);
    case SYS_LIVE_DOMAIN_COUNT:
        break;
    }
    return refuse(error, capacity, "live apply", "the domain is unknown");
}
