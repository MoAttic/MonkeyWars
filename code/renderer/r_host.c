/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_host.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** One platform host: the copied table, the window event hook, the quit flag and the lifecycle state. */
struct R_Host {
    R_HostSys sys;
    R_HostEventHookFn event;
    void *event_user;
    bool sys_open;
    bool quit;
    bool have_picture;
    atomic_int paused;
    atomic_uint_fast64_t epoch;
    R_HostLifecycleHookFn lifecycle;
    void *lifecycle_user;
};

/**
 * Records a lifecycle change the platform raised, on the window thread.
 *
 * @param context The R_Host the hook was set for.
 * @param event What happened to the window or surface.
 * @param epoch Lifecycle epoch the platform advanced to.
 */
static void on_lifecycle(void *context, Sys_LifecycleEvent event, uint64_t epoch) {
    R_Host *host = context;
    const int paused = event == SYS_LIFECYCLE_SUSPEND || event == SYS_LIFECYCLE_SURFACE_LOST;
    atomic_store(&host->paused, paused);
    atomic_store(&host->epoch, epoch);
    if (host->lifecycle)
        host->lifecycle(host->lifecycle_user, paused);
}

static void on_event(void *context, const void *event) {
    R_Host *host = context;
    if (host->event)
        host->event(host->event_user, event);
}

static bool sys_complete(const R_HostSys *sys) {
    if (!sys)
        return false;
    const bool running = sys->init && sys->shutdown && sys->poll_input;
    const bool showing = sys->present && sys->capture_to_memory && sys->free_capture;
    const bool drawing = sys->render_target_size && sys->update_resources && sys->render;
    return running && showing && drawing;
}

R_Host *R_HostOpen(const R_HostSys *sys, const R_HostConfig *config) {
    if (!sys_complete(sys) || !config)
        return NULL;
    R_Host *host = calloc(1, sizeof *host);
    if (!host)
        return NULL;
    host->sys = *sys;
    const Sys_Config sys_config = {.application_id = config->application_id,
                                   .window_title = config->window_title,
                                   .width = config->width,
                                   .height = config->height,
                                   .headless = config->headless};
    if (!host->sys.init(&sys_config)) {
        free(host);
        return NULL;
    }
    host->sys_open = true;
    if (host->sys.set_lifecycle_hook)
        host->sys.set_lifecycle_hook(on_lifecycle, host);
    return host;
}

void R_HostClose(R_Host *host) {
    if (!host)
        return;
    if (host->sys_open && host->sys.set_lifecycle_hook)
        host->sys.set_lifecycle_hook(NULL, NULL);
    if (host->sys_open && host->sys.set_audio_device_hook)
        host->sys.set_audio_device_hook(NULL, NULL);
    if (host->sys_open && host->sys.set_event_hook)
        host->sys.set_event_hook(NULL, NULL);
    if (host->sys_open)
        host->sys.shutdown();
    free(host);
}

bool R_HostEvents(R_Host *host, Sys_Input *input) {
    if (!host)
        return false;
    Sys_Input local;
    memset(&local, 0, sizeof local);
    if (!host->sys.poll_input(&local))
        host->quit = true;
    if (local.quit)
        host->quit = true;
    if (input)
        *input = local;
    return !host->quit;
}

bool R_HostPaused(const R_Host *host) { return host && atomic_load(&host->paused); }

uint64_t R_HostLifecycleEpoch(const R_Host *host) {
    return host ? (uint64_t)atomic_load(&host->epoch) : 0;
}

void R_HostQuit(R_Host *host) {
    if (host)
        host->quit = true;
}

bool R_HostDisplay(R_Host *host, const Sys_DisplayRequest *request, char *error, size_t error_size) {
    if (error && error_size)
        error[0] = '\0';
    if (!host || !request || !host->sys.apply_display)
        return false;
    return host->sys.apply_display(request, error, error_size);
}

bool R_HostInfo(R_Host *host, Sys_DisplayInfo *info) {
    if (info)
        memset(info, 0, sizeof *info);
    if (!host || !info)
        return false;
    return host->sys.get_display_info && host->sys.get_display_info(info);
}

bool R_HostTopology(R_Host *host, Sys_MonitorInfo *monitors, size_t capacity, size_t *count,
                               char *renderer, size_t renderer_size) {
    return host && host->sys.get_topology &&
           host->sys.get_topology(monitors, capacity, count, renderer, renderer_size, NULL, 0);
}

bool R_HostPresentMode(R_Host *host, Sys_PresentMode mode) {
    return host && host->sys.set_present_mode && host->sys.set_present_mode(mode);
}

bool R_HostMsaa(R_Host *host, uint32_t samples) {
    return host && host->sys.set_msaa && host->sys.set_msaa(samples);
}

bool R_HostMonitor(R_Host *host, uint32_t monitor) {
    return host && host->sys.set_monitor && host->sys.set_monitor(monitor);
}

void R_HostAudioHook(R_Host *host, Sys_AudioDeviceHook hook, void *context) {
    if (host && host->sys.set_audio_device_hook)
        host->sys.set_audio_device_hook(hook, context);
}

void R_HostTarget(R_Host *host, uint32_t *width, uint32_t *height) {
    uint32_t w = 0, h = 0;
    if (!host || !host->sys.render_target_size || !host->sys.render_target_size(&w, &h))
        w = h = 0;
    if (width)
        *width = w;
    if (height)
        *height = h;
}

void R_HostLifecycleHook(R_Host *host, R_HostLifecycleHookFn hook, void *user) {
    if (!host)
        return;
    host->lifecycle = hook;
    host->lifecycle_user = user;
}

/**
 * Shows the frame the platform drew last.
 *
 * @param host Host to present on.
 * @return True when the platform presented. False, with the host closed, when it could not.
 */
bool R_HostPresent(R_Host *host) {
    if (!host)
        return false;
    if (!host->sys.present()) {
        host->quit = true;
        return false;
    }
    host->have_picture = true;
    return true;
}

bool R_HostClosed(const R_Host *host) { return !host || host->quit; }

/* Packs a capture of sw by sh bytes red, green, blue into w by h RGBA words, each taken from the nearest source pixel. */
static void rgb_to_rgba(const unsigned char *rgb, uint32_t sw, uint32_t sh, uint32_t *rgba, uint32_t w, uint32_t h) {
    for (uint32_t y = 0; y < h; ++y) {
        const uint32_t sy = (uint32_t)((uint64_t)y * sh / h);
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t sx = (uint32_t)((uint64_t)x * sw / w);
            const unsigned char *p = rgb + ((size_t)sy * sw + sx) * 3;
            /* The bytes in memory are red, green, blue, opaque. */
            const unsigned char out[4] = {p[0], p[1], p[2], 0xff};
            memcpy(&rgba[(size_t)y * w + x], out, 4);
        }
    }
}

/* Whether a capture was taken and holds pixels. */
static bool capture_whole(bool taken, const unsigned char *rgb, uint32_t sw, uint32_t sh) {
    if (!taken || !rgb)
        return false;
    return sw && sh;
}

bool R_HostRead(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!host || !rgba)
        return false;
    if (!w || !h || !host->have_picture)
        return false;
    unsigned char *rgb = NULL;
    uint32_t sw = 0, sh = 0;
    const bool taken = host->sys.capture_to_memory(&rgb, &sw, &sh);
    if (!capture_whole(taken, rgb, sw, sh)) {
        if (rgb)
            host->sys.free_capture(rgb);
        return false;
    }
    rgb_to_rgba(rgb, sw, sh, rgba, w, h);
    host->sys.free_capture(rgb);
    return true;
}

bool R_HostCaptureRgba(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!host || !rgba)
        return false;
    if (!w || !h || !host->sys.read_armed_capture)
        return false;
    unsigned char *rgb = NULL;
    uint32_t sw = 0, sh = 0;
    const bool taken = host->sys.read_armed_capture(&rgb, &sw, &sh);
    if (!capture_whole(taken, rgb, sw, sh)) {
        if (rgb)
            host->sys.free_capture(rgb);
        return false;
    }
    rgb_to_rgba(rgb, sw, sh, rgba, w, h);
    host->sys.free_capture(rgb);
    return true;
}

bool R_HostCaptureFile(R_Host *host, const char *path) {
    if (!host || !path || !host->have_picture)
        return false;
    return host->sys.capture_file && host->sys.capture_file(path);
}

bool R_HostCapturePending(R_Host *host) {
    return host && host->sys.capture_pending && host->sys.capture_pending();
}

bool R_HostSizes(R_Host *host, uint32_t *window_w, uint32_t *window_h, uint32_t *render_w,
                            uint32_t *render_h) {
    uint32_t ww = 0, wh = 0, rw = 0, rh = 0;
    const bool ok = host && host->sys.video_size && host->sys.video_size(&ww, &wh);
    if (ok)
        R_HostTarget(host, &rw, &rh);
    else
        ww = wh = 0;
    if (window_w)
        *window_w = ww;
    if (window_h)
        *window_h = wh;
    if (render_w)
        *render_w = rw;
    if (render_h)
        *render_h = rh;
    return ok;
}

bool R_HostMaxDimensions(R_Host *host, uint32_t *width, uint32_t *height) {
    Sys_DisplayInfo info;
    const bool ok = R_HostInfo(host, &info);
    if (width)
        *width = ok ? info.max_texture : 0;
    if (height)
        *height = ok ? info.max_texture : 0;
    return ok;
}

bool R_HostMsaaSupported(R_Host *host, uint32_t samples) {
    return host && host->sys.msaa_supported && host->sys.msaa_supported(samples);
}

bool R_HostBrightness(R_Host *host, int percent) {
    return host && host->sys.set_brightness && host->sys.set_brightness(percent);
}

bool R_HostTextureFilter(R_Host *host, int mode) {
    return host && host->sys.set_texture_filter && host->sys.set_texture_filter(mode);
}

bool R_HostWorldSmooth(R_Host *host, int on) {
    return host && host->sys.set_world_smooth && host->sys.set_world_smooth(on);
}

bool R_HostWindowMode(R_Host *host, int mode) {
    if (!host || mode < 0 || mode > 2)
        return false;
    return host->sys.set_window_mode && host->sys.set_window_mode(mode);
}

struct SDL_Window *R_HostWindow(R_Host *host) {
    return host && host->sys.window ? host->sys.window() : NULL;
}

bool R_HostEventHook(R_Host *host, R_HostEventHookFn hook, void *context) {
    if (!host || !host->sys.set_event_hook)
        return false;
    host->event = hook;
    host->event_user = context;
    if (hook)
        host->sys.set_event_hook(on_event, host);
    else
        host->sys.set_event_hook(NULL, NULL);
    return true;
}

bool R_HostCaptureArm(R_Host *host) {
    return host && host->sys.arm_capture && host->sys.arm_capture();
}

bool R_HostCaptureRead(R_Host *host, unsigned char **rgb, uint32_t *w, uint32_t *h) {
    return host && host->sys.read_armed_capture && host->sys.read_armed_capture(rgb, w, h);
}

void R_HostFreeCapture(R_Host *host, unsigned char *rgb) {
    if (host && rgb)
        host->sys.free_capture(rgb);
}

void R_HostStopText(R_Host *host, const char *text) {
    const char *shown = text && *text ? text : "stopped";
    (void)fprintf(stderr, "boot-stop: %s\n", shown);
    if (!host || !host->have_picture)
        return;
    for (int i = 0; i < 2; ++i)
        (void)host->sys.present();
}
