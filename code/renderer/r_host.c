/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_host.h"

#include "renderer/r_marks.h"
#include "r_overlay_text.h"
#include "r_queue.h"
#include "r_render.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct R_Host {
    R_HostSys sys;
    uint32_t surface;
    R_HostEventHookFn event;
    void *event_user;
    bool sys_open;
    bool quit;
    R_Present *present;
    R_FrameInterp *interp;
    uint32_t target_w, target_h;
    uint32_t *drawn; /* the colour images a task drew, by physical address */
    size_t drawn_count, drawn_capacity;
    bool have_picture;
    R_PresentStats last;
    bool have_last;
    size_t unsupported;
    atomic_int paused;
    atomic_uint_fast64_t epoch;
    R_HostLifecycleHookFn lifecycle;
    void *lifecycle_user;
};

static bool backend_update(void *user, const R_Mesh *resources, size_t keep) {
    const R_Host *host = user;
    return host->sys.update_resources(resources, keep);
}

static bool backend_render(void *user, const R_CommandList *commands) {
    const R_Host *host = user;
    return host->sys.render(commands);
}

static bool backend_capture(void *user, const char *path) {
    const R_Host *host = user;
    return host->sys.capture_file && host->sys.capture_file(path);
}

static bool display_present(void *user) {
    const R_Host *host = user;
    return host->sys.present();
}

static bool display_read(void *user, uint32_t *rgba, uint32_t w, uint32_t h) {
    return R_HostRead(user, rgba, w, h);
}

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
    return sys && sys->init && sys->shutdown && sys->poll_input && sys->present && sys->capture_to_memory &&
           sys->free_capture && sys->render_target_size && sys->update_resources && sys->render;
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
    const R_PresentBackend backend = {backend_update, backend_render, backend_capture, host};
    host->present = R_PresentOpen(&backend);
    if (host->present) {
        const R_FrameInterpDisplay display = {display_present, display_read, host};
        host->interp = R_FrameInterpOpen(host->present, &display);
    }
    if (!host->interp) {
        R_HostClose(host);
        return NULL;
    }
    /* The model capture keeps the factors of the matrices that move only through this lookup. Without it every frame is a
     * still frame and the present waits for the 60 Hz retrace. */
    R_RenderSetMatrixSample(R_FrameInterpMatrixSample, host->interp);
    R_HostTarget(host, &host->target_w, &host->target_h);
    R_FrameInterpSetTarget(host->interp, host->target_w, host->target_h);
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
    /* The lookup points into the interpolation, so it goes first, and only when it is this host's. */
    if (host->interp && R_RenderMatrixSampleUser() == host->interp)
        R_RenderSetMatrixSample(NULL, NULL);
    R_FrameInterpClose(host->interp);
    R_PresentClose(host->present);
    if (host->sys_open)
        host->sys.shutdown();
    free(host->drawn);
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

bool R_HostPaused(const R_Host *host) { return host && atomic_load(&((R_Host *)host)->paused); }

uint64_t R_HostLifecycleEpoch(const R_Host *host) {
    return host ? (uint64_t)atomic_load(&((R_Host *)host)->epoch) : 0;
}

void R_HostQuit(R_Host *host) {
    if (host)
        host->quit = true;
}

bool R_HostDisplay(R_Host *host, const Sys_DisplayRequest *request, float *applied_scale, char *error,
                              size_t error_size) {
    if (error && error_size)
        error[0] = '\0';
    if (!host || !request || !host->sys.apply_display)
        return false;
    if (!host->sys.apply_display(request, applied_scale, error, error_size))
        return false;
    R_HostTarget(host, &host->target_w, &host->target_h);
    R_FrameInterpSetTarget(host->interp, host->target_w, host->target_h);
    return true;
}

bool R_HostInfo(R_Host *host, Sys_DisplayInfo *info) {
    if (info)
        memset(info, 0, sizeof *info);
    return host && info && host->sys.get_display_info && host->sys.get_display_info(info);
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

void R_HostGroupBegin(R_Host *host) {
    if (host)
        R_FrameInterpGroupBegin(host->interp);
}

int R_HostGroupEnd(R_Host *host) { return host ? R_FrameInterpGroupEnd(host->interp) : 0; }

static bool remember_surface(R_Host *host, uint32_t surface) {
    for (size_t i = 0; i < host->drawn_count; ++i)
        if (host->drawn[i] == surface)
            return true;
    if (host->drawn_count == host->drawn_capacity) {
        const size_t capacity = host->drawn_capacity ? host->drawn_capacity * 2 : 8;
        uint32_t *grown = realloc(host->drawn, capacity * sizeof *grown);
        if (!grown)
            return false;
        host->drawn = grown;
        host->drawn_capacity = capacity;
    }
    host->drawn[host->drawn_count++] = surface;
    return true;
}

uint32_t R_HostSurface(const R_Host *host) { return host ? host->surface : 0; }

int R_HostPresentScene(R_Host *host, const void *key) {
    R_Scene scene = {0};
    if (!host || !R_QueueTakeScene(key, &scene))
        return 0;
    host->surface = scene.surface;
    R_HostTarget(host, &host->target_w, &host->target_h);
    R_FrameInterpBuildTick(host->interp, scene.tick);
    R_FrameInterpSetTarget(host->interp, host->target_w, host->target_h);
    R_FrameInterpList(host->interp, &scene.items, scene.surface);
    R_PresentStats drawn = {0};
    const bool ok = R_PresentList(host->present, &scene.items, true, host->target_w, host->target_h, NULL, &drawn);
    const int count = (int)scene.items.count;
    R_ListFree(&scene.items);
    if (!ok || !remember_surface(host, scene.surface))
        return 0;
    host->last = drawn;
    host->have_last = true;
    host->unsupported += drawn.skipped_unsupported;
    host->have_picture = true;
    return count + 1; /* Include the frame clear, even for an empty scene. */
}

bool R_HostLast(const R_Host *host, R_PresentStats *stats) {
    if (!host || !host->have_last)
        return false;
    if (stats)
        *stats = host->last;
    return true;
}


size_t R_HostUnsupported(const R_Host *host) { return host ? host->unsupported : 0; }

bool R_HostPresent(R_Host *host, uint32_t surface) {
    if (!host || !host->have_picture)
        return false;
    for (size_t i = 0; i < host->drawn_count; ++i)
        if (host->drawn[i] == surface) {
            if (!host->sys.present()) {
                host->quit = true;
                return false;
            }
            return true;
        }
    return false;
}

bool R_HostClosed(const R_Host *host) { return !host || host->quit; }

uint64_t R_HostInterpSelect(R_Host *host, uint32_t surface, int sequence) {
    return host ? R_FrameInterpSelect(host->interp, surface, sequence) : 0;
}

void R_HostInterpLateLook(R_Host *host, float yaw, float pitch) {
    if (host)
        R_FrameInterpSetLateLook(host->interp, yaw, pitch);
}

bool R_HostInterpDraw(R_Host *host, float alpha) {
    if (!host)
        return false;
    R_HostTarget(host, &host->target_w, &host->target_h);
    R_FrameInterpSetTarget(host->interp, host->target_w, host->target_h);
    if (!R_FrameInterpDraw(host->interp, alpha))
        return false;
    host->have_picture = true;
    return true;
}

bool R_HostInterpPresent(R_Host *host) {
    return host && R_FrameInterpPresent(host->interp) != 0;
}

int R_HostInterpRead(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    return host ? R_FrameInterpRead(host->interp, rgba, w, h) : 0;
}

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

bool R_HostRead(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!host || !rgba || !w || !h || !host->have_picture)
        return false;
    unsigned char *rgb = NULL;
    uint32_t sw = 0, sh = 0;
    if (!host->sys.capture_to_memory(&rgb, &sw, &sh) || !rgb || !sw || !sh) {
        if (rgb)
            host->sys.free_capture(rgb);
        return false;
    }
    rgb_to_rgba(rgb, sw, sh, rgba, w, h);
    host->sys.free_capture(rgb);
    return true;
}

bool R_HostCaptureRgba(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!host || !rgba || !w || !h || !host->sys.read_armed_capture)
        return false;
    unsigned char *rgb = NULL;
    uint32_t sw = 0, sh = 0;
    if (!host->sys.read_armed_capture(&rgb, &sw, &sh) || !rgb || !sw || !sh) {
        if (rgb)
            host->sys.free_capture(rgb);
        return false;
    }
    rgb_to_rgba(rgb, sw, sh, rgba, w, h);
    host->sys.free_capture(rgb);
    return true;
}

bool R_HostCaptureFile(R_Host *host, const char *path) {
    return host && path && host->have_picture && R_PresentCapture(host->present, path);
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
    return host && mode >= 0 && mode <= 2 && host->sys.set_window_mode && host->sys.set_window_mode(mode);
}

struct SDL_Window *R_HostWindow(R_Host *host) {
    return host && host->sys.window ? host->sys.window() : NULL;
}

bool R_HostEventHook(R_Host *host, R_HostEventHookFn hook, void *context) {
    if (!host || !host->sys.set_event_hook)
        return false;
    host->event = hook;
    host->event_user = context;
    host->sys.set_event_hook(hook ? on_event : NULL, hook ? host : NULL);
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
    fprintf(stderr, "boot-stop: %s\n", shown);
    R_OverlayTextSet(shown, -1, 2);
    if (!host || !host->have_picture)
        return;
    for (int i = 0; i < 2; ++i)
        (void)host->sys.present();
}
