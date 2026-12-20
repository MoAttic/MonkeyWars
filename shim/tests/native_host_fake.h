/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_TEST_NATIVE_HOST_FAKE_H
#define N64C_TEST_NATIVE_HOST_FAKE_H
/* A fake platform for tests of the native host (render/native_host.h) and of the frame loop that runs on it. It stands
 * in for every call the loop makes of the platform: window, events, display, topology, present, capture, lifecycle,
 * audio device and window events, and the picture settings. Every call is counted, what it answers is set through
 * host_fake, and a platform event can be raised by hand. Include it in one translation unit of a test. */
#include "render/native_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FAKE_UNUSED __attribute__((unused))

typedef struct {
    int inits, shutdowns, polls, presents, renders, updates, arms, frees, applies, monitors, msaas, modes;
    int brightness_calls, filter_calls, smooth_calls, window_mode_calls, event_hook_sets, captures_pending_asked;
    bool quit_next, refuse_init, refuse_render;
    bool capture_pending;
    bool headless;
    uint32_t width, height;        /* the window and, with no render scale, the render target */
    uint32_t render_w, render_h;    /* nonzero: a render target other than the window */
    uint32_t max_texture;
    uint32_t msaa_ok;               /* the one sample count the platform supports besides 1 */
    float refresh_hz;
    int brightness, filter, smooth, window_mode;
    size_t passes;                  /* the passes of the last render */
    char capture_path[128];
    Sys_LifecycleHook lifecycle;
    void *lifecycle_user;
    Sys_AudioDeviceHook audio;
    N64cHostEventHook event;
    void *event_user;
    Sys_PresentMode mode;
} N64cHostFake;

static N64cHostFake host_fake FAKE_UNUSED;

static bool fake_init(const Sys_Config *config) {
    ++host_fake.inits;
    if (host_fake.refuse_init)
        return false;
    host_fake.headless = config->headless;
    host_fake.width = (uint32_t)config->width;
    host_fake.height = (uint32_t)config->height;
    return true;
}
static void fake_shutdown(void) { ++host_fake.shutdowns; }
static bool fake_poll(Sys_Input *input) {
    ++host_fake.polls;
    input->quit = host_fake.quit_next;
    return true;
}
static bool fake_apply(const Sys_DisplayRequest *request, float *applied, char *error, size_t error_size) {
    ++host_fake.applies;
    if (request->width == 1) {
        snprintf(error, error_size, "refused");
        return false;
    }
    if (request->width) {
        host_fake.width = request->width;
        host_fake.height = request->height;
    }
    if (applied)
        *applied = request->scale;
    return true;
}
static bool fake_info(Sys_DisplayInfo *info) {
    info->refresh_hz = host_fake.refresh_hz ? host_fake.refresh_hz : 144.0f;
    info->max_texture = host_fake.max_texture;
    info->vsync_available = true;
    info->vrr_available = true;
    return true;
}
static bool fake_topology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer, size_t renderer_size,
                          char *adapter, size_t adapter_size) {
    (void)adapter;
    (void)adapter_size;
    if (capacity)
        snprintf(monitors[0].name, sizeof monitors[0].name, "fake");
    *count = 2;
    if (renderer && renderer_size)
        snprintf(renderer, renderer_size, "fake");
    return true;
}
static bool fake_mode(Sys_PresentMode mode) {
    ++host_fake.modes;
    if (mode == SYS_PRESENT_MAILBOX)
        return false;
    host_fake.mode = mode;
    return true;
}
static bool fake_msaa(uint32_t samples) {
    ++host_fake.msaas;
    return samples == 4;
}
static bool fake_monitor(uint32_t monitor) {
    ++host_fake.monitors;
    return monitor == 1;
}
static void fake_lifecycle_hook(Sys_LifecycleHook hook, void *user) {
    host_fake.lifecycle = hook;
    host_fake.lifecycle_user = user;
}
static void fake_audio_hook(Sys_AudioDeviceHook hook, void *user) {
    (void)user;
    host_fake.audio = hook;
}
static uint64_t fake_epoch(void) { return 7; }
static bool fake_present(void) {
    ++host_fake.presents;
    return true;
}
/* The capture is two by two pixels, bytes 1 to 12. */
static bool fake_capture_memory(unsigned char **rgb, uint32_t *w, uint32_t *h) {
    *w = 2;
    *h = 2;
    *rgb = malloc(12);
    if (!*rgb)
        return false;
    for (int i = 0; i < 12; ++i)
        (*rgb)[i] = (unsigned char)(i + 1);
    return true;
}
static void fake_free(unsigned char *rgb) {
    ++host_fake.frees;
    free(rgb);
}
static bool fake_arm(void) {
    ++host_fake.arms;
    return true;
}
static bool fake_capture_file(const char *path) {
    snprintf(host_fake.capture_path, sizeof host_fake.capture_path, "%s", path);
    return true;
}
static bool fake_target(uint32_t *w, uint32_t *h) {
    *w = host_fake.render_w ? host_fake.render_w : host_fake.width;
    *h = host_fake.render_h ? host_fake.render_h : host_fake.height;
    return host_fake.width != 0;
}
static bool fake_video_size(uint32_t *w, uint32_t *h) {
    *w = host_fake.width;
    *h = host_fake.height;
    return host_fake.width != 0;
}
static int fake_window_object;
static struct SDL_Window *fake_window(void) {
    return host_fake.headless ? NULL : (struct SDL_Window *)&fake_window_object;
}
static bool fake_update(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    ++host_fake.updates;
    return true;
}
static bool fake_render(const R_CommandList *commands) {
    ++host_fake.renders;
    host_fake.passes = commands->pass_count;
    return !host_fake.refuse_render && R_Validate(commands);
}
static bool fake_msaa_supported(uint32_t samples) { return samples == 1 || samples == 4 || samples == host_fake.msaa_ok; }
static bool fake_capture_pending(void) {
    ++host_fake.captures_pending_asked;
    return host_fake.capture_pending;
}
static bool fake_brightness(int percent) {
    ++host_fake.brightness_calls;
    if (percent < 0 || percent > 200)
        return false;
    host_fake.brightness = percent;
    return true;
}
static bool fake_filter(int mode) {
    ++host_fake.filter_calls;
    if (mode < 0 || mode > 2)
        return false;
    host_fake.filter = mode;
    return true;
}
static bool fake_smooth(int on) {
    ++host_fake.smooth_calls;
    host_fake.smooth = on != 0;
    return true;
}
static bool fake_window_mode(int mode) {
    ++host_fake.window_mode_calls;
    host_fake.window_mode = mode;
    return true;
}
static void fake_event_hook(N64cHostEventHook hook, void *context) {
    ++host_fake.event_hook_sets;
    host_fake.event = hook;
    host_fake.event_user = context;
}

static const N64cHostSys host_fake_table FAKE_UNUSED = {
    .init = fake_init,
    .shutdown = fake_shutdown,
    .poll_input = fake_poll,
    .apply_display = fake_apply,
    .get_display_info = fake_info,
    .get_topology = fake_topology,
    .set_present_mode = fake_mode,
    .set_msaa = fake_msaa,
    .set_monitor = fake_monitor,
    .set_lifecycle_hook = fake_lifecycle_hook,
    .set_audio_device_hook = fake_audio_hook,
    .lifecycle_epoch = fake_epoch,
    .present = fake_present,
    .capture_to_memory = fake_capture_memory,
    .free_capture = fake_free,
    .arm_capture = fake_arm,
    .read_armed_capture = fake_capture_memory,
    .capture_file = fake_capture_file,
    .render_target_size = fake_target,
    .update_resources = fake_update,
    .render = fake_render,
    .video_size = fake_video_size,
    .window = fake_window,
    .msaa_supported = fake_msaa_supported,
    .capture_pending = fake_capture_pending,
    .set_brightness = fake_brightness,
    .set_texture_filter = fake_filter,
    .set_world_smooth = fake_smooth,
    .set_window_mode = fake_window_mode,
    .set_event_hook = fake_event_hook,
};

/* Raises the platform's lifecycle hook as the window would. */
FAKE_UNUSED static void host_fake_lifecycle(Sys_LifecycleEvent event, uint64_t epoch) {
    if (host_fake.lifecycle)
        host_fake.lifecycle(host_fake.lifecycle_user, event, epoch);
}
/* Raises a window event as the platform would, through the hook the host set. */
FAKE_UNUSED static void host_fake_event(const void *event) {
    if (host_fake.event)
        host_fake.event(host_fake.event_user, event);
}

#endif
