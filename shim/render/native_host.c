/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_host.h"

#include "gfx/n64c_native_markers.h"
#include "native_overlay_text.h"
#include "native_queue.h"
#include "native_render.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What the translation's hooks share: the interpolation they feed and the colour image the list named. */
typedef struct {
    N64cNativeInterp *interp;
    uint32_t surface;
} TranslateContext;

typedef struct {
    N64cDlMarker marker;
    size_t order;
} OrderedMarker;

struct N64cNativeHost {
    /* The marker lists of a task, kept from task to task and only grown, so a steady task allocates none. */
    OrderedMarker *ordered;
    size_t ordered_capacity;
    N64cDlMarker *flat;
    size_t flat_capacity;
    N64cHostSys sys;
    TranslateContext translate;
    N64cHostEventHook event;
    void *event_user;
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

static int hook_color_image(void *user, uint32_t phys, uint32_t width, uint32_t height, uintptr_t extra[2]) {
    (void)width;
    (void)height;
    (void)extra;
    ((TranslateContext *)user)->surface = phys;
    return 0; /* nothing is added to the list */
}

static void hook_matrix_bound(void *user, const uintptr_t cmd[2], uintptr_t guest_addr) {
    n64c_native_interp_matrix_bound(((TranslateContext *)user)->interp, cmd, guest_addr);
}

static void on_event(void *context, const void *event) {
    N64cNativeHost *host = context;
    if (host->event)
        host->event(host->event_user, event);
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
    host->translate.interp = host->interp;
    /* The extractor keeps the factors of the matrices that move only through this lookup. Without it every frame is a
     * still frame and the present waits for the 60 Hz retrace. */
    n64c_native_render_set_matrix_sample(n64c_native_interp_matrix_sample, host->interp);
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
    if (host->sys_open && host->sys.set_event_hook)
        host->sys.set_event_hook(NULL, NULL);
    /* The lookup points into the interpolation, so it goes first, and only when it is this host's. */
    if (host->interp && n64c_native_render_matrix_sample_user() == host->interp)
        n64c_native_render_set_matrix_sample(NULL, NULL);
    n64c_native_interp_close(host->interp);
    n64c_native_present_close(host->present);
    n64c_dl_arena_free(&host->arena);
    if (host->sys_open)
        host->sys.shutdown();
    free(host->drawn);
    free(host->ordered);
    free(host->flat);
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

uint32_t n64c_native_host_surface(const N64cNativeHost *host) { return host ? host->translate.surface : 0; }

static int cmp_ordered_marker(const void *a, const void *b) {
    const OrderedMarker *x = a, *y = b;
    if (x->marker.phys != y->marker.phys)
        return x->marker.phys < y->marker.phys ? -1 : 1;
    return x->order < y->order ? -1 : x->order > y->order ? 1 : 0;
}

static bool push_marker(OrderedMarker **list, size_t *count, size_t *cap, uint32_t phys, uintptr_t w0, uintptr_t w1) {
    if (*count == *cap) {
        const size_t next = *cap ? *cap * 2 : 32;
        OrderedMarker *grown = realloc(*list, next * sizeof *grown);
        if (!grown)
            return false;
        *list = grown;
        *cap = next;
    }
    (*list)[*count] = (OrderedMarker){.marker = {.phys = phys, .w0 = w0, .w1 = w1}, .order = *count};
    (*count)++;
    return true;
}

/* Where the queued native items of a root land: after the span markers at the same address, as the tags they replace
 * followed the span's own marker. */
typedef struct {
    OrderedMarker **list;
    size_t *count, *cap;
    uint32_t dl_phys, mask;
} QueueEmit;

static void emit_queued(void *user, size_t offset, uintptr_t w0, uintptr_t w1) {
    QueueEmit *q = user;
    if (offset > q->mask)
        return;
    (void)push_marker(q->list, q->count, q->cap, (q->dl_phys + (uint32_t)offset) & 0x1FFFFFFFu, w0, w1);
}

static uint32_t clamp_q12(float v) {
    if (v <= 0.0f)
        return 0u;
    const float q = v * 4.0f + 0.5f;
    return q >= 4095.0f ? 4095u : (uint32_t)q;
}

/* The sorted markers of the list, in the host's scratch: valid until the next task. */
static N64cDlMarker *collect_markers(N64cNativeHost *host, const N64cGfxMem *mem, uint32_t dl, size_t *out_count) {
    *out_count = 0;
    if (!mem || !mem->base || mem->replay)
        return NULL;
    const uint32_t dl_phys = dl & 0x1FFFFFFFu;
    const void *root_host = mem->base + (dl_phys & mem->mask);
    OrderedMarker *ordered = host->ordered;
    size_t count = 0, cap = host->ordered_capacity;
    unsigned panel_slot = 0;
    for (int set = 0; set < (int)N64C_MARKERS_SETS; ++set) {
        N64cMarkerSection *sections = NULL;
        const size_t n = n64c_native_markers_take((N64cMarkerSet)set, root_host, &sections);
        for (size_t i = 0; i < n; ++i) {
            const N64cMarkerSection *s = &sections[i];
            const uint32_t p0 = dl_phys + (uint32_t)s->begin;
            const uint32_t p1 = p0 + (uint32_t)s->source_size;
            if (set == N64C_MARKERS_FULL_WIDE) {
                (void)push_marker(&ordered, &count, &cap, p0, N64C_DL_MARKER, N64C_MARK_FULL_WIDE_BEGIN);
                (void)push_marker(&ordered, &count, &cap, p1, N64C_DL_MARKER, N64C_MARK_FULL_WIDE_END);
            } else if (set == N64C_MARKERS_HUD) {
                if (s->panel == N64C_MARKER_PANEL_BEGIN) {
                    const uint32_t kind = N64C_MARK_PANEL_BEGIN_BASE + (panel_slot++ % N64C_MARK_PANEL_SLOTS);
                    const uint32_t data = clamp_q12(s->panel_left) | (clamp_q12(s->panel_right) << 12);
                    (void)push_marker(&ordered, &count, &cap, p0, n64c_dl_span_w0(kind, data),
                                      n64c_dl_span_w1(kind, data));
                } else if (s->panel == N64C_MARKER_PANEL_END) {
                    (void)push_marker(&ordered, &count, &cap, p0, N64C_DL_MARKER, N64C_MARK_PANEL_END);
                } else if (s->begin_marker && s->end_marker) {
                    (void)push_marker(&ordered, &count, &cap, p0, N64C_DL_MARKER, s->begin_marker);
                    (void)push_marker(&ordered, &count, &cap, p1, N64C_DL_MARKER, s->end_marker);
                }
            }
        }
        n64c_native_markers_free(sections, n);
    }
    QueueEmit queued = {&ordered, &count, &cap, dl_phys, mem->mask};
    const size_t taken = n64c_native_queue_take(root_host, emit_queued, &queued);
    static unsigned long tasks;
    if (++tasks <= 8 || tasks % 600 == 0) /* the first tasks and then a count: what the native queue hands each root */
        fprintf(stderr, "native-queue: task %lu root %p took %zu items, %zu pending, %zu dropped\n", tasks, root_host,
                taken, n64c_native_queue_pending(), n64c_native_queue_dropped());
    host->ordered = ordered; /* push_marker may have grown it */
    host->ordered_capacity = cap;
    if (!count)
        return NULL;
    qsort(ordered, count, sizeof *ordered, cmp_ordered_marker);
    if (host->flat_capacity < count) {
        N64cDlMarker *bigger = realloc(host->flat, count * sizeof *bigger);
        if (!bigger)
            return NULL;
        host->flat = bigger;
        host->flat_capacity = count;
    }
    for (size_t i = 0; i < count; ++i)
        host->flat[i] = ordered[i].marker;
    *out_count = count;
    return host->flat;
}

int n64c_native_host_run_task(N64cNativeHost *host, const N64cGfxMem *mem, uint32_t dl, N64cDlStats *stats) {
    N64cDlStats local;
    memset(&local, 0, sizeof local);
    if (!host || !mem)
        return 0;
    n64c_dl_arena_reset(&host->arena);
    host->translate.surface = 0;
    uint32_t tick16 = 0;
    if (mem->base && !mem->replay &&
        n64c_native_queue_take_build_tick(mem->base + ((dl & 0x1FFFFFFFu) & mem->mask), &tick16))
        n64c_native_interp_build_tick(host->interp, tick16); /* before the translation binds the frame's matrices */
    size_t marker_count = 0;
    N64cDlMarker *markers = collect_markers(host, mem, dl, &marker_count);
    N64cDlHooks hooks;
    memset(&hooks, 0, sizeof hooks);
    hooks.user = &host->translate;
    hooks.color_image = hook_color_image;
    hooks.matrix_bound = hook_matrix_bound;
    hooks.markers = markers;
    hooks.marker_count = marker_count;
    const uintptr_t *root = n64c_dl_translate(mem, dl, &host->arena, &local, &hooks);
    if (stats)
        *stats = local;
    if (!root)
        return 0;
    n64c_native_host_target(host, &host->target_w, &host->target_h);
    if (!host->target_w || !host->target_h)
        return 0;
    n64c_native_interp_set_target(host->interp, host->target_w, host->target_h);
    const uint32_t surface = host->translate.surface;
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
        if (host->drawn[i] == surface) {
            if (!host->sys.present()) {
                host->quit = true;
                return false;
            }
            return true;
        }
    return false;
}

bool n64c_native_host_closed(const N64cNativeHost *host) { return !host || host->quit; }

uint64_t n64c_native_host_interp_select(N64cNativeHost *host, uint32_t surface, int sequence) {
    return host ? n64c_native_interp_select(host->interp, surface, sequence) : 0;
}

void n64c_native_host_interp_late_look(N64cNativeHost *host, float yaw, float pitch) {
    if (host)
        n64c_native_interp_set_late_look(host->interp, yaw, pitch);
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
    rgb_to_rgba(rgb, sw, sh, rgba, w, h);
    host->sys.free_capture(rgb);
    return true;
}

bool n64c_native_host_capture_rgba(N64cNativeHost *host, uint32_t *rgba, uint32_t w, uint32_t h) {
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

bool n64c_native_host_capture_file(N64cNativeHost *host, const char *path) {
    return host && path && host->have_picture && n64c_native_present_capture(host->present, path);
}

bool n64c_native_host_capture_pending(N64cNativeHost *host) {
    return host && host->sys.capture_pending && host->sys.capture_pending();
}

bool n64c_native_host_sizes(N64cNativeHost *host, uint32_t *window_w, uint32_t *window_h, uint32_t *render_w,
                            uint32_t *render_h) {
    uint32_t ww = 0, wh = 0, rw = 0, rh = 0;
    const bool ok = host && host->sys.video_size && host->sys.video_size(&ww, &wh);
    if (ok)
        n64c_native_host_target(host, &rw, &rh);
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

bool n64c_native_host_max_dimensions(N64cNativeHost *host, uint32_t *width, uint32_t *height) {
    Sys_DisplayInfo info;
    const bool ok = n64c_native_host_info(host, &info);
    if (width)
        *width = ok ? info.max_texture : 0;
    if (height)
        *height = ok ? info.max_texture : 0;
    return ok;
}

bool n64c_native_host_msaa_supported(N64cNativeHost *host, uint32_t samples) {
    return host && host->sys.msaa_supported && host->sys.msaa_supported(samples);
}

bool n64c_native_host_brightness(N64cNativeHost *host, int percent) {
    return host && host->sys.set_brightness && host->sys.set_brightness(percent);
}

bool n64c_native_host_texture_filter(N64cNativeHost *host, int mode) {
    return host && host->sys.set_texture_filter && host->sys.set_texture_filter(mode);
}

bool n64c_native_host_world_smooth(N64cNativeHost *host, int on) {
    return host && host->sys.set_world_smooth && host->sys.set_world_smooth(on);
}

bool n64c_native_host_window_mode(N64cNativeHost *host, int mode) {
    return host && mode >= 0 && mode <= 2 && host->sys.set_window_mode && host->sys.set_window_mode(mode);
}

struct SDL_Window *n64c_native_host_window(N64cNativeHost *host) {
    return host && host->sys.window ? host->sys.window() : NULL;
}

bool n64c_native_host_event_hook(N64cNativeHost *host, N64cHostEventHook hook, void *context) {
    if (!host || !host->sys.set_event_hook)
        return false;
    host->event = hook;
    host->event_user = context;
    host->sys.set_event_hook(hook ? on_event : NULL, hook ? host : NULL);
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
