/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native host (render/native_host.h) on a fake platform, over a real translation: a task is translated, drawn on the
 * render target, remembered by its colour image and shown by the present of that image. Events, lifecycle, display,
 * capture and the stop text go through the table. */
#include "gfx/n64c_dl.h"
#include "render/native_host.h"
#include "render/native_overlay_text.h"
#include "render/native_render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static struct {
    int inits, shutdowns, polls, presents, renders, updates, arms, frees, applies, monitors, msaas, modes;
    bool quit_next, refuse_init;
    Sys_LifecycleHook lifecycle;
    void *lifecycle_user;
    Sys_AudioDeviceHook audio;
    uint32_t width, height;
    size_t passes;
} fake;

static bool f_init(const Sys_Config *config) {
    ++fake.inits;
    if (fake.refuse_init)
        return false;
    fake.width = (uint32_t)config->width;
    fake.height = (uint32_t)config->height;
    return true;
}
static void f_shutdown(void) { ++fake.shutdowns; }
static bool f_poll(Sys_Input *input) {
    ++fake.polls;
    input->quit = fake.quit_next;
    return true;
}
static bool f_apply(const Sys_DisplayRequest *request, float *applied, char *error, size_t error_size) {
    ++fake.applies;
    if (request->width == 1) {
        snprintf(error, error_size, "refused");
        return false;
    }
    if (request->width) {
        fake.width = request->width;
        fake.height = request->height;
    }
    if (applied)
        *applied = request->scale;
    return true;
}
static bool f_info(Sys_DisplayInfo *info) {
    info->refresh_hz = 144.0f;
    return true;
}
static bool f_topology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer, size_t renderer_size,
                       char *adapter, size_t adapter_size) {
    (void)monitors;
    (void)capacity;
    (void)adapter;
    (void)adapter_size;
    *count = 2;
    snprintf(renderer, renderer_size, "fake");
    return true;
}
static bool f_mode(Sys_PresentMode mode) {
    ++fake.modes;
    return mode != SYS_PRESENT_MAILBOX;
}
static bool f_msaa(uint32_t samples) {
    ++fake.msaas;
    return samples == 4;
}
static bool f_monitor(uint32_t monitor) {
    ++fake.monitors;
    return monitor == 1;
}
static void f_lifecycle_hook(Sys_LifecycleHook hook, void *user) {
    fake.lifecycle = hook;
    fake.lifecycle_user = user;
}
static void f_audio_hook(Sys_AudioDeviceHook hook, void *user) {
    (void)user;
    fake.audio = hook;
}
static uint64_t f_epoch(void) { return 7; }
static bool f_present(void) {
    ++fake.presents;
    return true;
}
static bool f_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) {
    *w = 2;
    *h = 2;
    *rgb = malloc(12);
    if (!*rgb)
        return false;
    for (int i = 0; i < 12; ++i)
        (*rgb)[i] = (unsigned char)(i + 1);
    return true;
}
static void f_free(unsigned char *rgb) {
    ++fake.frees;
    free(rgb);
}
static bool f_arm(void) {
    ++fake.arms;
    return true;
}
static bool f_target(uint32_t *w, uint32_t *h) {
    *w = fake.width;
    *h = fake.height;
    return fake.width != 0;
}
static bool f_update(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    ++fake.updates;
    return true;
}
static bool f_render(const R_CommandList *commands) {
    ++fake.renders;
    fake.passes = commands->pass_count;
    return R_Validate(commands);
}

static const N64cHostSys table = {
    .init = f_init,
    .shutdown = f_shutdown,
    .poll_input = f_poll,
    .apply_display = f_apply,
    .get_display_info = f_info,
    .get_topology = f_topology,
    .set_present_mode = f_mode,
    .set_msaa = f_msaa,
    .set_monitor = f_monitor,
    .set_lifecycle_hook = f_lifecycle_hook,
    .set_audio_device_hook = f_audio_hook,
    .lifecycle_epoch = f_epoch,
    .present = f_present,
    .capture_to_memory = f_capture,
    .free_capture = f_free,
    .arm_capture = f_arm,
    .read_armed_capture = f_capture,
    .render_target_size = f_target,
    .update_resources = f_update,
    .render = f_render,
};

static void command(uint32_t *memory, uint32_t physical, uint32_t w0, uint32_t w1) {
    memory[physical / 4] = w0;
    memory[physical / 4 + 1] = w1;
}

static int hook_calls, hook_paused;
static void on_pause(void *user, int paused) {
    (void)user;
    ++hook_calls;
    hook_paused = paused;
}

int main(void) {
    const N64cNativeHostConfig config = {.application_id = "native-host-test", .window_title = "test", .width = 640,
                                         .height = 480, .headless = true};
    check(n64c_native_host_open(NULL, &config) == NULL, "no table is refused");
    N64cHostSys incomplete = table;
    incomplete.render = NULL;
    check(n64c_native_host_open(&incomplete, &config) == NULL && fake.inits == 0, "a table with no render is refused");
    fake.refuse_init = true;
    check(n64c_native_host_open(&table, &config) == NULL, "a platform that does not open gives no host");
    fake.refuse_init = false;
    fake.inits = 0;

    N64cNativeHost *host = n64c_native_host_open(&table, &config);
    check(host != NULL && fake.inits == 1, "the host opens the platform once");
    if (!host)
        return EXIT_FAILURE;
    uint32_t w = 0, h = 0;
    n64c_native_host_target(host, &w, &h);
    check(w == 640 && h == 480, "the target is the platform's");

    /* Nothing drawn yet. */
    check(!n64c_native_host_present(host, 0x1000), "no picture, no present");
    uint32_t pixels[4];
    check(!n64c_native_host_read(host, pixels, 2, 2), "no picture, no read back");

    uint32_t id_texels[4] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xff00ffffu};
    const R_TextureHandle texture = R_RegisterTexture(2, 2, (const uint8_t *)id_texels);
    R_MaterialDef def = R_MaterialDefault(texture);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_Quad quad = {.x = 100, .y = 100, .width = 32, .height = 32, .src_width = 2, .src_height = 2, .color = {1, 1, 1, 1}};
    R_NativeDraw *built = R_NativeDrawFromQuads(&quad, 1, material, 320, 240, NULL);
    check(built != NULL, "build a quad draw");
    if (!built)
        return EXIT_FAILURE;
    const uint64_t draw_id = n64c_native_render_submit_draw(built);
    R_NativeDrawFree(built);
    check(draw_id != 0, "store the quad draw");

    uint32_t memory[1024];
    memset(memory, 0, sizeof memory);
    command(memory, 0x100, n64c_dl_fill_color_w0(200, 100, 50), n64c_dl_fill_color_w1(255));
    command(memory, 0x108, n64c_dl_fill_rect_w0(20, 30), n64c_dl_fill_rect_w1(120, 130));
    command(memory, 0x110, n64c_dl_draw_w0(draw_id), n64c_dl_draw_w1(draw_id));
    command(memory, 0x118, 0xDF000000u, 0);
    const N64cGfxMem mem = {.base = (const uint8_t *)memory, .mask = sizeof memory - 1, .replay = 0};

    N64cDlStats stats;
    n64c_native_host_group_begin(host);
    const int commands = n64c_native_host_run_task(host, &mem, 0x80000100u, 0x2000, &stats);
    check(commands > 0, "the task is translated and drawn");
    check(fake.renders == 1 && fake.passes == 2, "the fill and the stored draw are two passes");
    N64cPresentStats last;
    check(n64c_native_host_last(host, &last) && last.fills == 1 && last.draws == 1 && last.passes == 2,
          "the last task's stats are kept for the harness");
    check(n64c_native_host_foreign(host) == 0 &&n64c_native_host_unsupported(host) == 0,
          "nothing is left to the guest");
    check(n64c_native_host_group_end(host) == 1, "a still frame is not kept for interpolation");
    check(n64c_native_host_interp_select(host, 0x2000, 0) == 0, "a still frame has no interpolation");

    /* The present is by the image the task drew. */
    check(n64c_native_host_present(host, 0x2000) && fake.presents == 1, "the image drawn is shown");
    check(!n64c_native_host_present(host, 0x3000) && fake.presents == 1, "an image no task drew is not shown");

    /* A picture read back is the last one drawn, scaled to the size asked, bytes red green blue opaque. */
    check(n64c_native_host_read(host, pixels, 2, 2) && fake.frees == 1, "the picture reads back and the capture is freed");
    unsigned char first[4];
    memcpy(first, &pixels[0], 4);
    check(first[0] == 1 && first[1] == 2 && first[2] == 3 && first[3] == 0xff, "the first pixel is the capture's");
    uint32_t big[16];
    check(n64c_native_host_read(host, big, 4, 4), "the picture reads back at another size");

    /* A list that cannot be translated is refused. */
    check(n64c_native_host_run_task(host, NULL, 0, 0, NULL) == 0, "no memory is no task");

    /* Window capture. */
    unsigned char *rgb = NULL;
    uint32_t cw = 0, ch = 0;
    check(n64c_native_host_capture_arm(host) && fake.arms == 1, "the capture arms");
    check(n64c_native_host_capture_read(host, &rgb, &cw, &ch) && rgb && cw == 2 && ch == 2, "the armed capture reads");
    n64c_native_host_free_capture(host, rgb);

    /* Events and lifecycle. */
    Sys_Input input;
    check(n64c_native_host_events(host, &input) && !input.quit, "the window stays open");
    check(!n64c_native_host_paused(host), "not paused at first");
    n64c_native_host_lifecycle_hook(host, on_pause, NULL);
    check(fake.lifecycle != NULL, "the platform's lifecycle hook is set");
    if (fake.lifecycle) {
        fake.lifecycle(fake.lifecycle_user, SYS_LIFECYCLE_SUSPEND, 3);
        check(n64c_native_host_paused(host) && hook_calls == 1 && hook_paused == 1 &&
                  n64c_native_host_lifecycle_epoch(host) == 3,
              "a suspend pauses and runs the frame loop's hook");
        fake.lifecycle(fake.lifecycle_user, SYS_LIFECYCLE_RESUME, 4);
        check(!n64c_native_host_paused(host) && hook_paused == 0 && n64c_native_host_lifecycle_epoch(host) == 4,
              "a resume goes on");
    }
    fake.quit_next = true;
    check(!n64c_native_host_events(host, NULL), "a close request ends the loop");
    fake.quit_next = false;
    check(!n64c_native_host_events(host, NULL), "and it stays ended");

    /* Display. */
    char error[64];
    float applied = 0.0f;
    const Sys_DisplayRequest ask = {.mode = SYS_WINDOW_WINDOWED, .width = 1280, .height = 720, .scale = 1.5f};
    check(n64c_native_host_display(host, &ask, &applied, error, sizeof error) && applied == 1.5f, "a display change applies");
    n64c_native_host_target(host, &w, &h);
    check(w == 1280 && h == 720, "the target follows the window");
    const Sys_DisplayRequest bad = {.width = 1};
    check(!n64c_native_host_display(host, &bad, &applied, error, sizeof error) && !strcmp(error, "refused"),
          "a refused change says why");
    Sys_DisplayInfo info;
    check(n64c_native_host_info(host, &info) && info.refresh_hz == 144.0f, "the display info is the platform's");
    Sys_MonitorInfo monitors[2];
    size_t count = 0;
    char renderer[16];
    check(n64c_native_host_topology(host, monitors, 2, &count, renderer, sizeof renderer) && count == 2 &&
              !strcmp(renderer, "fake"),
          "the topology is the platform's");
    check(n64c_native_host_present_mode(host, SYS_PRESENT_VSYNC) && !n64c_native_host_present_mode(host, SYS_PRESENT_MAILBOX),
          "a present mode the platform cannot do is refused");
    check(n64c_native_host_msaa(host, 4) && !n64c_native_host_msaa(host, 8), "an MSAA count it cannot do is refused");
    check(n64c_native_host_monitor(host, 1) && !n64c_native_host_monitor(host, 5), "a monitor is chosen");
    n64c_native_host_audio_hook(host, NULL, NULL);
    check(fake.audio == NULL, "the audio hook goes through");

    /* The stop text goes to the overlay and shows the last picture again. */
    const int presents = fake.presents;
    n64c_native_host_stop_text(host, "STOPPED");
    char text[32];
    check(n64c_native_overlay_text_get(text, sizeof text, NULL, NULL) == 7 && !strcmp(text, "STOPPED"),
          "the stop text is the overlay text, drawn in the game's font");
    check(fake.presents == presents + 2, "the last picture is shown again");

    n64c_native_host_close(host);
    check(fake.shutdowns == 1 && fake.lifecycle == NULL, "close releases the platform and its hook");
    n64c_native_render_reset();

    if (failures) {
        fprintf(stderr, "native_host: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
