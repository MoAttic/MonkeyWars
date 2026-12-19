/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_host.h"

#include "native_overlay_text.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct N64cNativeHost {
    N64cHostSys sys;
    bool sys_open;
    bool quit;
    N64cNativePresent *present;
    N64cNativeInterp *interp;
    N64cDlArena arena;
    uint32_t target_w, target_h;
    uint32_t *drawn; /* the colour images a task drew, by physical address */
    size_t drawn_count, drawn_capacity;
    bool have_picture;
    N64cPresentStats last;
    bool have_last;
    size_t foreign, unsupported;
    atomic_int paused;
    atomic_uint_fast64_t epoch;
    N64cNativeHostLifecycleHook lifecycle;
    void *lifecycle_user;
};

static bool backend_update(void *user, const R_Mesh *resources, size_t keep) {
    const N64cNativeHost *host = user;
    return host->sys.update_resources(resources, keep);
}

static bool backend_render(void *user, const R_CommandList *commands) {
    const N64cNativeHost *host = user;
    return host->sys.render(commands);
}

static bool backend_capture(void *user, const char *path) {
    const N64cNativeHost *host = user;
    return host->sys.capture_file && host->sys.capture_file(path);
}

static bool display_present(void *user) {
    const N64cNativeHost *host = user;
    return host->sys.present();
}

static bool display_read(void *user, uint32_t *rgba, uint32_t w, uint32_t h) {
    return n64c_native_host_read(user, rgba, w, h);
}

static void on_lifecycle(void *context, Sys_LifecycleEvent event, uint64_t epoch) {
    N64cNativeHost *host = context;
    const int paused = event == SYS_LIFECYCLE_SUSPEND || event == SYS_LIFECYCLE_SURFACE_LOST;
    atomic_store(&host->paused, paused);
    atomic_store(&host->epoch, epoch);
    if (host->lifecycle)
        host->lifecycle(host->lifecycle_user, paused);
}

static bool sys_complete(const N64cHostSys *sys) {
    return sys && sys->init && sys->shutdown && sys->poll_input && sys->present && sys->capture_to_memory &&
           sys->free_capture && sys->render_target_size && sys->update_resources && sys->render;
}

N64cNativeHost *n64c_native_host_open(const N64cHostSys *sys, const N64cNativeHostConfig *config) {
    if (!sys_complete(sys) || !config)
        return NULL;
    N64cNativeHost *host = calloc(1, sizeof *host);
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
    const N64cPresentBackend backend = {backend_update, backend_render, backend_capture, host};
    host->present = n64c_native_present_open(&backend);
    if (host->present) {
        const N64cInterpDisplay display = {display_present, display_read, host};
        host->interp = n64c_native_interp_open(host->present, &display);
    }
    if (!host->interp) {
        n64c_native_host_close(host);
        return NULL;
    }
    n64c_native_host_target(host, &host->target_w, &host->target_h);
    n64c_native_interp_set_target(host->interp, host->target_w, host->target_h);
    return host;
}

void n64c_native_host_close(N64cNativeHost *host) {
    if (!host)
        return;
    if (host->sys_open && host->sys.set_lifecycle_hook)
        host->sys.set_lifecycle_hook(NULL, NULL);
    if (host->sys_open && host->sys.set_audio_device_hook)
        host->sys.set_audio_device_hook(NULL, NULL);
    n64c_native_interp_close(host->interp);
    n64c_native_present_close(host->present);
    n64c_dl_arena_free(&host->arena);
    if (host->sys_open)
        host->sys.shutdown();
    free(host->drawn);
    free(host);
}

bool n64c_native_host_events(N64cNativeHost *host, Sys_Input *input) {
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

bool n64c_native_host_paused(const N64cNativeHost *host) { return host && atomic_load(&((N64cNativeHost *)host)->paused); }

uint64_t n64c_native_host_lifecycle_epoch(const N64cNativeHost *host) {
    return host ? (uint64_t)atomic_load(&((N64cNativeHost *)host)->epoch) : 0;
}

void n64c_native_host_quit(N64cNativeHost *host) {
    if (host)
        host->quit = true;
}

bool n64c_native_host_display(N64cNativeHost *host, const Sys_DisplayRequest *request, float *applied_scale, char *error,
                              size_t error_size) {
    if (error && error_size)
        error[0] = '\0';
    if (!host || !request || !host->sys.apply_display)
        return false;
    if (!host->sys.apply_display(request, applied_scale, error, error_size))
        return false;
    n64c_native_host_target(host, &host->target_w, &host->target_h);
    n64c_native_interp_set_target(host->interp, host->target_w, host->target_h);
    return true;
}

bool n64c_native_host_info(N64cNativeHost *host, Sys_DisplayInfo *info) {
    if (info)
        memset(info, 0, sizeof *info);
    return host && info && host->sys.get_display_info && host->sys.get_display_info(info);
}

bool n64c_native_host_topology(N64cNativeHost *host, Sys_MonitorInfo *monitors, size_t capacity, size_t *count,
                               char *renderer, size_t renderer_size) {
    return host && host->sys.get_topology &&
           host->sys.get_topology(monitors, capacity, count, renderer, renderer_size, NULL, 0);
}

bool n64c_native_host_present_mode(N64cNativeHost *host, Sys_PresentMode mode) {
    return host && host->sys.set_present_mode && host->sys.set_present_mode(mode);
}

bool n64c_native_host_msaa(N64cNativeHost *host, uint32_t samples) {
    return host && host->sys.set_msaa && host->sys.set_msaa(samples);
}

bool n64c_native_host_monitor(N64cNativeHost *host, uint32_t monitor) {
    return host && host->sys.set_monitor && host->sys.set_monitor(monitor);
}

void n64c_native_host_audio_hook(N64cNativeHost *host, Sys_AudioDeviceHook hook, void *context) {
    if (host && host->sys.set_audio_device_hook)
        host->sys.set_audio_device_hook(hook, context);
}

void n64c_native_host_target(N64cNativeHost *host, uint32_t *width, uint32_t *height) {
    uint32_t w = 0, h = 0;
    if (!host || !host->sys.render_target_size || !host->sys.render_target_size(&w, &h))
        w = h = 0;
    if (width)
        *width = w;
    if (height)
        *height = h;
}

void n64c_native_host_lifecycle_hook(N64cNativeHost *host, N64cNativeHostLifecycleHook hook, void *user) {
    if (!host)
        return;
    host->lifecycle = hook;
    host->lifecycle_user = user;
}

void n64c_native_host_group_begin(N64cNativeHost *host) {
    if (host)
        n64c_native_interp_group_begin(host->interp);
}

int n64c_native_host_group_end(N64cNativeHost *host) { return host ? n64c_native_interp_group_end(host->interp) : 0; }

static bool remember_surface(N64cNativeHost *host, uint32_t surface) {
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

int n64c_native_host_run_task(N64cNativeHost *host, const N64cGfxMem *mem, uint32_t dl, uint32_t surface,
                              N64cDlStats *stats) {
    N64cDlStats local;
    memset(&local, 0, sizeof local);
    if (!host || !mem)
        return 0;
    n64c_dl_arena_reset(&host->arena);
    N64cDlHooks hooks;
    memset(&hooks, 0, sizeof hooks);
    hooks.user = host->interp;
    hooks.matrix_bound = n64c_native_interp_matrix_bound;
    hooks.build_tick = n64c_native_interp_build_tick;
    const uintptr_t *root = n64c_dl_translate(mem, dl, &host->arena, &local, &hooks);
    if (stats)
        *stats = local;
    if (!root)
        return 0;
    n64c_native_host_target(host, &host->target_w, &host->target_h);
    if (!host->target_w || !host->target_h)
        return 0;
    n64c_native_interp_set_target(host->interp, host->target_w, host->target_h);
    n64c_native_interp_task(host->interp, root, surface);
    N64cPresentStats drawn;
    memset(&drawn, 0, sizeof drawn);
    if (!n64c_native_present_frame(host->present, root, host->target_w, host->target_h, NULL, &drawn))
        return 0;
    host->last = drawn;
    host->have_last = true;
    host->foreign += drawn.foreign;
    host->unsupported += drawn.skipped_unsupported;
    host->have_picture = true;
    if (surface && !remember_surface(host, surface))
        return 0;
    return local.commands ? (int)local.commands : 1;
}

bool n64c_native_host_last(const N64cNativeHost *host, N64cPresentStats *stats) {
    if (!host || !host->have_last)
        return false;
    if (stats)
        *stats = host->last;
    return true;
}

size_t n64c_native_host_foreign(const N64cNativeHost *host) { return host ? host->foreign : 0; }

size_t n64c_native_host_unsupported(const N64cNativeHost *host) { return host ? host->unsupported : 0; }

bool n64c_native_host_present(N64cNativeHost *host, uint32_t surface) {
    if (!host || !host->have_picture)
        return false;
    for (size_t i = 0; i < host->drawn_count; ++i)
        if (host->drawn[i] == surface)
            return host->sys.present();
    return false;
}

uint64_t n64c_native_host_interp_select(N64cNativeHost *host, uint32_t surface, int sequence) {
    return host ? n64c_native_interp_select(host->interp, surface, sequence) : 0;
}

bool n64c_native_host_interp_draw(N64cNativeHost *host, float alpha) {
    if (!host)
        return false;
    n64c_native_host_target(host, &host->target_w, &host->target_h);
    n64c_native_interp_set_target(host->interp, host->target_w, host->target_h);
    if (!n64c_native_interp_draw(host->interp, alpha))
        return false;
    host->have_picture = true;
    return true;
}

bool n64c_native_host_interp_present(N64cNativeHost *host) {
    return host && n64c_native_interp_present(host->interp) != 0;
}

int n64c_native_host_interp_read(N64cNativeHost *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    return host ? n64c_native_interp_read(host->interp, rgba, w, h) : 0;
}

bool n64c_native_host_read(N64cNativeHost *host, uint32_t *rgba, uint32_t w, uint32_t h) {
    if (!host || !rgba || !w || !h || !host->have_picture)
        return false;
    unsigned char *rgb = NULL;
    uint32_t sw = 0, sh = 0;
    if (!host->sys.capture_to_memory(&rgb, &sw, &sh) || !rgb || !sw || !sh) {
        if (rgb)
            host->sys.free_capture(rgb);
        return false;
    }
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
    host->sys.free_capture(rgb);
    return true;
}

bool n64c_native_host_capture_arm(N64cNativeHost *host) {
    return host && host->sys.arm_capture && host->sys.arm_capture();
}

bool n64c_native_host_capture_read(N64cNativeHost *host, unsigned char **rgb, uint32_t *w, uint32_t *h) {
    return host && host->sys.read_armed_capture && host->sys.read_armed_capture(rgb, w, h);
}

void n64c_native_host_free_capture(N64cNativeHost *host, unsigned char *rgb) {
    if (host && rgb)
        host->sys.free_capture(rgb);
}

void n64c_native_host_stop_text(N64cNativeHost *host, const char *text) {
    const char *shown = text && *text ? text : "stopped";
    fprintf(stderr, "boot-stop: %s\n", shown);
    n64c_native_overlay_text_set(shown, -1, 2);
    if (!host || !host->have_picture)
        return;
    for (int i = 0; i < 2; ++i)
        (void)host->sys.present();
}
