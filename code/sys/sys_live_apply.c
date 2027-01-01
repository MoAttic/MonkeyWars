/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_live_apply.h"

#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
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
    Com_Text(error, capacity, "%s: %s", what, cause[0] ? cause : "the platform refused without a reason");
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
    int width, height, mode, aspect;
    if (!cvars || !out || Sys_CvarInt(cvars, SYS_CVAR_WINDOW_WIDTH, &width))
        return false;
    if (Sys_CvarInt(cvars, SYS_CVAR_WINDOW_HEIGHT, &height) || Sys_CvarInt(cvars, SYS_CVAR_FULLSCREEN, &mode) ||
        Sys_CvarInt(cvars, SYS_CVAR_ASPECT_RATIO, &aspect))
        return false;
    if (width < 0 || height < 0 || (width == 0) != (height == 0))
        return false;
    *out = (SysDisplay){.width = (unsigned)width,
                        .height = (unsigned)height,
                        .mode = mode,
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
    if (!cap || Sys_CvarInt(cvars, SYS_CVAR_FPS_UNLOCK, &unlock) || Sys_CvarInt(cvars, SYS_CVAR_VSYNC, &vsync))
        return false;
    if (Sys_CvarInt(cvars, SYS_CVAR_VRR, &vrr) || !Sys_FpsCapParse(cap, &hz))
        return false;
    int policy = SYS_CAP_AUTO;
    if (strcmp(cap, "auto") != 0)
        policy = hz ? SYS_CAP_FIXED : SYS_CAP_MAX;
    *out = (SysPresentation){.unlock = unlock != 0,
                             .vsync = vsync != 0,
                             .vrr = vrr != 0,
                             .cap_policy = policy,
                             .cap_hz = hz};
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
    Com_Text(what, sizeof what, "%s %d and %s %d", SYS_CVAR_SMP, smp, SYS_CVAR_WORKER_THREADS, workers);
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
    Com_Text(what, sizeof what, "%s %s and %s %s", SYS_CVAR_RENDERER, renderer, SYS_CVAR_ADAPTER, adapter);
    return refuse(error, capacity, what, cause);
}

/**
 * Applies the display domain: the monitor, the window mode and the size. The blur of the output is no part of it: the
 * renderer reads that setting at every frame, so a refused window mode never takes it back.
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
    int monitor;
    if (!SysLive_ReadDisplay(cvars, &want) || Sys_CvarInt(cvars, SYS_CVAR_DISPLAY, &monitor))
        return refuse(error, capacity, "display", "a display cvar is missing or holds an invalid value");
    char cause[SYS_LIVE_ERROR] = "";
    char what[128];
    if (!platform->monitor(platform->user, (unsigned)monitor, cause, sizeof cause)) {
        Com_Text(what, sizeof what, "%s %d", SYS_CVAR_DISPLAY, monitor);
        return refuse(error, capacity, what, cause);
    }
    if (!platform->display(platform->user, &want, &got, cause, sizeof cause)) {
        const char *mode = "windowed";
        if (want.mode != 0)
            mode = want.mode == 1 ? "borderless" : "fullscreen";
        Com_Text(what, sizeof what, "display %s %ux%u", mode, want.width, want.height);
        return refuse(error, capacity, what, cause);
    }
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
    Com_Text(what, sizeof what, "%s %d, %s %d, %s %s", SYS_CVAR_VSYNC, want.vsync, SYS_CVAR_VRR, want.vrr,
             SYS_CVAR_FPS_CAP, Sys_CvarText(cvars, SYS_CVAR_FPS_CAP));
    return refuse(error, capacity, what, cause);
}

/* What the player set for the lights of the levels, the weapons and the props. */
typedef struct {
    int mode, weapon, prop, shadow, bump;
} Lighting;

/** A cvar and where its number goes. */
typedef struct CvarRow {
    const char *name;
    int *value;
} CvarRow;

/**
 * Reads the numbers of some cvars.
 *
 * @param cvars Registry that holds them.
 * @param rows The cvars.
 * @param count Their number.
 * @return True when every one is registered.
 */
static bool read_rows(const MoTechCvarRegistry *cvars, const CvarRow *rows, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (Sys_CvarInt(cvars, rows[i].name, rows[i].value))
            return false;
    return true;
}

/**
 * Reads the lighting cvars.
 *
 * @param cvars Registry that holds them.
 * @param out Receives the settings.
 * @return True when every one is registered.
 */
static bool read_lighting(const MoTechCvarRegistry *cvars, Lighting *out) {
    const CvarRow rows[] = {{"r_levelDynamicLighting", &out->mode},
                            {"r_weaponDynamicLighting", &out->weapon},
                            {"r_propDynamicLighting", &out->prop},
                            {"r_shadowQuality", &out->shadow},
                            {"r_bumpMaps", &out->bump}};
    return read_rows(cvars, rows, sizeof rows / sizeof *rows);
}

/**
 * Applies the lights. With dynamic lighting off the weapon lights, the prop lights and the shadows are off too, whatever their
 * own settings hold.
 *
 * @param platform The platform calls.
 * @param want The settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when they are in force.
 */
static bool apply_lighting(const SysLivePlatform *platform, const Lighting *want, char *error, size_t capacity) {
    const Lighting off = {.bump = want->bump};
    const Lighting *shown = want->mode ? want : &off;
    char cause[SYS_LIVE_ERROR] = "";
    if (platform->lighting(platform->user, shown->mode, shown->weapon != 0, shown->prop != 0, shown->shadow, shown->bump != 0,
                           cause, sizeof cause))
        return true;
    char what[64];
    Com_Text(what, sizeof what, "r_levelDynamicLighting %d", want->mode);
    return refuse(error, capacity, what, cause);
}

/**
 * Applies the filters of the shown picture.
 *
 * @param platform The platform calls.
 * @param oled_care The mode of OLED Care.
 * @param crt Whether the CRT lines are on.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when both are in force.
 */
static bool apply_filters(const SysLivePlatform *platform, int oled_care, bool crt, char *error, size_t capacity) {
    char cause[SYS_LIVE_ERROR] = "";
    char what[64];
    if (!platform->oled_care(platform->user, oled_care, cause, sizeof cause)) {
        Com_Text(what, sizeof what, "r_oledCare %d", oled_care);
        return refuse(error, capacity, what, cause);
    }
    if (platform->crt(platform->user, crt, cause, sizeof cause))
        return true;
    Com_Text(what, sizeof what, "r_crt %d", crt ? 1 : 0);
    return refuse(error, capacity, what, cause);
}

/**
 * Reads the field of view of every seat, 0 for one that follows r_fov.
 *
 * @param cvars Registry that holds the settings.
 * @param player_fov Receives the degrees.
 * @return False when one is not registered.
 */
static bool read_player_fov(const MoTechCvarRegistry *cvars, int player_fov[COM_SEAT_MAX]) {
    for (int player = 0; player < COM_SEAT_MAX; ++player) {
        char name[SYS_SEAT_CVAR_BYTES];
        const bool named = Com_SeatCvarName("r_fov", player, name, sizeof name) == COM_SEAT_OK;
        if (!named || Sys_CvarInt(cvars, name, &player_fov[player]) != MOTECH_OK)
            return false;
    }
    return true;
}

/**
 * Applies the graphics domain: the MSAA render targets, the sampler filter and the brightness, light and field of view
 * uniforms. The MSAA level comes first, since it is the one a device refuses most.
 *
 * @param platform The platform calls.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal.
 * @param capacity Size of the buffer.
 * @return True when every graphics setting is in force.
 */
static bool apply_graphics(const SysLivePlatform *platform, const MoTechCvarRegistry *cvars, char *error,
                           size_t capacity) {
    int brightness, filter, oled_care, crt, msaa, fov, fog, particles, interp;
    Lighting lighting;
    int player_fov[COM_SEAT_MAX];
    const CvarRow rows[] = {{"r_brightness", &brightness}, {"r_textureFilter", &filter}, {"r_msaa", &msaa},
                            {"r_fov", &fov},               {"r_fog", &fog},              {"r_particles", &particles},
                            {"r_texAnimInterp", &interp},  {"r_oledCare", &oled_care},   {"r_crt", &crt}};
    if (!read_rows(cvars, rows, sizeof rows / sizeof *rows) || !read_lighting(cvars, &lighting))
        return refuse(error, capacity, "graphics", "a graphics cvar is not registered");
    if (!read_player_fov(cvars, player_fov))
        return refuse(error, capacity, "graphics", "a field of view cvar is not registered");
    const char *method = Sys_CvarText(cvars, "r_aaMethod");
    if (!method)
        return refuse(error, capacity, "graphics", "the antialiasing method is not registered");
    char cause[SYS_LIVE_ERROR] = "";
    char what[64];
    const unsigned samples = msaa > 1 && !strcmp(method, "msaa") ? (unsigned)msaa : 1u;
    if (!platform->msaa(platform->user, samples, cause, sizeof cause)) {
        Com_Text(what, sizeof what, "r_msaa %d", msaa);
        return refuse(error, capacity, what, cause);
    }
    if (!platform->texture_filter(platform->user, filter, cause, sizeof cause)) {
        Com_Text(what, sizeof what, "r_textureFilter %d", filter);
        return refuse(error, capacity, what, cause);
    }
    if (!apply_filters(platform, oled_care, crt != 0, error, capacity))
        return false;
    if (!platform->brightness(platform->user, brightness, cause, sizeof cause)) {
        Com_Text(what, sizeof what, "r_brightness %d", brightness);
        return refuse(error, capacity, what, cause);
    }
    if (!apply_lighting(platform, &lighting, error, capacity))
        return false;
    platform->fog(platform->user, fog);
    platform->particles(platform->user, particles);
    platform->texture_interp(platform->user, interp != 0);
    platform->fov(platform->user, -1, fov);
    for (int player = 0; player < COM_SEAT_MAX; ++player)
        if (player_fov[player])
            platform->fov(platform->user, player, player_fov[player]);
    return true;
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
        Com_Text(what, sizeof what, "fs_game %s", game[0] ? game : "(base game)");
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
    case SYS_LIVE_VFS_MODS:
        return apply_mods(platform, cvars, error, capacity);
    case SYS_LIVE_DOMAIN_COUNT:
        break;
    }
    return refuse(error, capacity, "live apply", "the domain is unknown");
}
