/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native host (render/r_host.h) on the fake platform of native_host_fake.h, over a real translation: a task is
 * translated, its colour image is found from the list, it is drawn on the render target, remembered by that image and
 * shown by the present of that image. Events, lifecycle, display, capture, picture settings and the stop text go through
 * the table. This test calls every host function once, which is the set a frame loop on the host can use. */
#include "gfx/n64c_dl.h"
#include "native_host_fake.h"
#include "render/native_overlay_text.h"
#include "render/r_render.h"
#include "renderer/r_interp.h"

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static void command(uint32_t *memory, uint32_t physical, uint32_t w0, uint32_t w1) {
    memory[physical / 4] = w0;
    memory[physical / 4 + 1] = w1;
}

static int hook_calls, hook_paused, events_seen;
static const void *last_event;
static void on_pause(void *user, int paused) {
    (void)user;
    ++hook_calls;
    hook_paused = paused;
}
static void on_window_event(void *user, const void *event) {
    (void)user;
    ++events_seen;
    last_event = event;
}

int main(void) {
    const R_HostConfig config = {.application_id = "native-host-test", .window_title = "test", .width = 640,
                                         .height = 480, .headless = true};
    check(R_HostOpen(NULL, &config) == NULL, "no table is refused");
    R_HostSys incomplete = host_fake_table;
    incomplete.render = NULL;
    check(R_HostOpen(&incomplete, &config) == NULL && host_fake.inits == 0, "a table with no render is refused");
    host_fake.refuse_init = true;
    check(R_HostOpen(&host_fake_table, &config) == NULL, "a platform that does not open gives no host");
    host_fake.refuse_init = false;
    host_fake.inits = 0;

    R_Host *host = R_HostOpen(&host_fake_table, &config);
    check(host != NULL && host_fake.inits == 1, "the host opens the platform once");
    if (!host)
        return EXIT_FAILURE;
    check(R_HostWindow(host) == NULL && R_HostWindow(NULL) == NULL,
          "a headless host has no window and no host has none");
    uint32_t w = 0, h = 0;
    R_HostTarget(host, &w, &h);
    check(w == 640 && h == 480, "the target is the platform's");

    /* Nothing drawn yet. */
    check(!R_HostPresent(host, 0x800) && !R_HostClosed(host), "no picture, no present, host stays open");
    uint32_t pixels[4];
    check(!R_HostRead(host, pixels, 2, 2), "no picture, no read back");
    N64cPresentStats last;
    check(!R_HostLast(host, &last) && R_HostSurface(host) == 0, "no task, no stats and no surface");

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
    const uint64_t draw_id = R_RenderSubmitDraw(built);
    R_NativeDrawFree(built);
    check(draw_id != 0, "store the quad draw");

    /* A list that names its colour image (G_SETCIMG, RGBA 16 bit, 320 wide, at 0x800), a fill and the stored draw. */
    uint32_t memory[1024];
    memset(memory, 0, sizeof memory);
    command(memory, 0x100, 0xFF10013Fu, 0x80000800u);
    command(memory, 0x108, n64c_dl_fill_color_w0(200, 100, 50), n64c_dl_fill_color_w1(255));
    command(memory, 0x110, n64c_dl_fill_rect_w0(20, 30), n64c_dl_fill_rect_w1(120, 130));
    command(memory, 0x118, n64c_dl_draw_w0(draw_id), n64c_dl_draw_w1(draw_id));
    command(memory, 0x120, 0xDF000000u, 0);
    const N64cGfxMem mem = {.base = (const uint8_t *)memory, .mask = sizeof memory - 1, .replay = 0};

    N64cDlStats stats;
    R_HostGroupBegin(host);
    const int commands = R_HostRunTask(host, &mem, 0x80000100u, &stats);
    check(commands > 0, "the task is translated and drawn");
    check(R_HostSurface(host) == 0x800, "the colour image is found from the list");
    check(host_fake.renders == 1 && host_fake.passes == 2, "the fill and the stored draw are two passes");
    check(host_fake.presents == 0, "a task draws and shows nothing, so it spends no swapchain frame");
    check(R_HostLast(host, &last) && last.fills == 1 && last.draws == 1 && last.passes == 2,
          "the last task's stats are kept for the runner");
    /* The colour image command is the guest's own and stays in the list, so at most it is counted. */
    check(R_HostForeign(host) <= 1 && R_HostUnsupported(host) == 0,
          "nothing but the colour image command is left to the guest");
    check(R_HostGroupEnd(host) == 1, "a still frame is not kept for interpolation");
    check(R_HostInterpSelect(host, 0x800, 0) == 0, "a still frame has no interpolation");

    /* The present is by the image the task drew. */
    check(R_HostPresent(host, 0x800) && host_fake.presents == 1, "the image drawn is shown");
    check(!R_HostPresent(host, 0x3000) && host_fake.presents == 1, "an image no task drew is not shown");

    /* A task that names no colour image is drawn and has no surface to show. */
    command(memory, 0x100, 0xE7000000u, 0);
    check(R_HostRunTask(host, &mem, 0x80000100u, NULL) > 0 && R_HostSurface(host) == 0,
          "a list with no colour image has no surface");

    /* A picture read back is the last one drawn, scaled to the size asked, bytes red green blue opaque. */
    check(R_HostRead(host, pixels, 2, 2) && host_fake.frees == 1, "the picture reads back and the capture is freed");
    unsigned char first[4];
    memcpy(first, &pixels[0], 4);
    check(first[0] == 1 && first[1] == 2 && first[2] == 3 && first[3] == 0xff, "the first pixel is the capture's");
    uint32_t big[16];
    check(R_HostRead(host, big, 4, 4), "the picture reads back at another size");
    check(R_HostRunTask(host, NULL, 0, NULL) == 0, "no memory is no task");
    host_fake.refuse_render = true;
    check(R_HostRunTask(host, &mem, 0x80000100u, NULL) == 0, "a frame the renderer refuses is no task");
    host_fake.refuse_render = false;

    /* Window capture, as raw bytes and as pixels. */
    unsigned char *rgb = NULL;
    uint32_t cw = 0, ch = 0;
    check(R_HostCaptureArm(host) && host_fake.arms == 1, "the capture arms");
    check(R_HostCaptureRead(host, &rgb, &cw, &ch) && rgb && cw == 2 && ch == 2, "the armed capture reads");
    R_HostFreeCapture(host, rgb);
    check(R_HostCaptureRgba(host, big, 4, 4) && big[0] == pixels[0], "the armed capture reads as pixels");
    check(R_HostCaptureFile(host, "shot.ppm") && !strcmp(host_fake.capture_path, "shot.ppm"),
          "the last picture goes to a file through the platform");
    check(!R_HostCapturePending(host), "no capture is pending");
    host_fake.capture_pending = true;
    check(R_HostCapturePending(host), "a pending capture is reported");

    /* Events and lifecycle. */
    Sys_Input input;
    check(R_HostEvents(host, &input) && !input.quit, "the window stays open");
    check(!R_HostPaused(host), "not paused at first");
    R_HostLifecycleHook(host, on_pause, NULL);
    check(host_fake.lifecycle != NULL, "the platform's lifecycle hook is set");
    host_fake_lifecycle(SYS_LIFECYCLE_SUSPEND, 3);
    check(R_HostPaused(host) && hook_calls == 1 && hook_paused == 1 && R_HostLifecycleEpoch(host) == 3,
          "a suspend pauses and runs the frame loop's hook");
    host_fake_lifecycle(SYS_LIFECYCLE_RESUME, 4);
    check(!R_HostPaused(host) && hook_paused == 0 && R_HostLifecycleEpoch(host) == 4, "a resume goes on");
    check(R_HostEventHook(host, on_window_event, NULL) && host_fake.event != NULL, "the event hook is set");
    int marker = 0;
    host_fake_event(&marker);
    check(events_seen == 1 && last_event == &marker, "a window event reaches the hook");
    check(R_HostEventHook(host, NULL, NULL) && host_fake.event == NULL, "the event hook is removed");
    host_fake.quit_next = true;
    check(!R_HostEvents(host, NULL), "a close request ends the loop");
    host_fake.quit_next = false;
    check(!R_HostEvents(host, NULL), "and it stays ended");

    /* Display. */
    char error[64];
    float applied = 0.0f;
    const Sys_DisplayRequest ask = {.mode = SYS_WINDOW_WINDOWED, .width = 1280, .height = 720, .scale = 1.5f};
    check(R_HostDisplay(host, &ask, &applied, error, sizeof error) && applied == 1.5f, "a display change applies");
    R_HostTarget(host, &w, &h);
    check(w == 1280 && h == 720, "the target follows the window");
    uint32_t ww = 0, wh = 0, rw = 0, rh = 0;
    host_fake.render_w = 2560;
    host_fake.render_h = 1440;
    check(R_HostSizes(host, &ww, &wh, &rw, &rh) && ww == 1280 && wh == 720 && rw == 2560 && rh == 1440,
          "the window and the render target sizes are told apart");
    host_fake.render_w = host_fake.render_h = 0;
    const Sys_DisplayRequest bad = {.width = 1};
    check(!R_HostDisplay(host, &bad, &applied, error, sizeof error) && !strcmp(error, "refused"),
          "a refused change says why");
    Sys_DisplayInfo info;
    check(R_HostInfo(host, &info) && info.refresh_hz == 144.0f, "the display info is the platform's");
    host_fake.max_texture = 16384;
    uint32_t mw = 0, mh = 0;
    check(R_HostMaxDimensions(host, &mw, &mh) && mw == 16384 && mh == 16384, "the largest target is the device's");
    Sys_MonitorInfo monitors[2];
    size_t count = 0;
    char renderer[16];
    check(R_HostTopology(host, monitors, 2, &count, renderer, sizeof renderer) && count == 2 &&
              !strcmp(renderer, "fake"),
          "the topology is the platform's");
    check(R_HostPresentMode(host, SYS_PRESENT_VSYNC) && !R_HostPresentMode(host, SYS_PRESENT_MAILBOX),
          "a present mode the platform cannot do is refused");
    check(R_HostMsaa(host, 4) && !R_HostMsaa(host, 8), "an MSAA count it cannot do is refused");
    check(R_HostMsaaSupported(host, 4) && !R_HostMsaaSupported(host, 8),
          "MSAA support is the platform's");
    check(R_HostMonitor(host, 1) && !R_HostMonitor(host, 5), "a monitor is chosen");
    R_HostAudioHook(host, NULL, NULL);
    check(host_fake.audio == NULL, "the audio hook goes through");

    /* Picture settings and the three state window mode. */
    check(R_HostBrightness(host, 80) && host_fake.brightness == 80 && !R_HostBrightness(host, 500),
          "brightness is set and a value the platform refuses is false");
    check(R_HostTextureFilter(host, 2) && host_fake.filter == 2 && !R_HostTextureFilter(host, 9),
          "the texture filter is set and a mode the platform refuses is false");
    check(R_HostWorldSmooth(host, 1) && host_fake.smooth == 1, "world smooth is set");
    check(R_HostWindowMode(host, 1) && host_fake.window_mode == 1 && R_HostWindowMode(host, 2) &&
              host_fake.window_mode == 2 && R_HostWindowMode(host, 0) && host_fake.window_mode == 0,
          "windowed, borderless and fullscreen are three modes");
    check(!R_HostWindowMode(host, 3) && !R_HostWindowMode(host, -1) && host_fake.window_mode_calls == 3,
          "a fourth mode is refused before the platform is asked");

    /* The stop text goes to the overlay and shows the last picture again. */
    const int presents = host_fake.presents;
    R_HostStopText(host, "STOPPED");
    char text[32];
    check(n64c_native_overlay_text_get(text, sizeof text, NULL, NULL) == 7 && !strcmp(text, "STOPPED"),
          "the stop text is the overlay text, drawn in the game's font");
    check(host_fake.presents == presents + 2, "the last picture is shown again");

    R_HostClose(host);
    check(host_fake.shutdowns == 1 && host_fake.lifecycle == NULL && host_fake.event == NULL,
          "close releases the platform and its hooks");

    /* A platform with none of the optional ops: the host calls say false and nothing else breaks. */
    R_HostSys bare = host_fake_table;
    bare.video_size = NULL;
    bare.msaa_supported = NULL;
    bare.capture_pending = NULL;
    bare.set_brightness = NULL;
    bare.set_texture_filter = NULL;
    bare.set_world_smooth = NULL;
    bare.set_window_mode = NULL;
    bare.set_event_hook = NULL;
    bare.window = NULL;
    const R_HostConfig live_config = {.application_id = "native-host-test", .window_title = "test", .width = 640,
                                              .height = 480, .headless = false};
    R_Host *live = R_HostOpen(&host_fake_table, &live_config);
    check(live != NULL && R_HostWindow(live) != NULL, "a live host hands out the platform window");
    R_HostClose(live);
    R_Host *live_bare = R_HostOpen(&bare, &live_config);
    check(live_bare != NULL && R_HostWindow(live_bare) == NULL, "a platform with no window op has none");
    R_HostClose(live_bare);
    R_Host *plain = R_HostOpen(&bare, &config);
    check(plain != NULL, "a platform without the optional ops opens");
    if (plain) {
        check(!R_HostBrightness(plain, 50) && !R_HostTextureFilter(plain, 1) &&
                  !R_HostWorldSmooth(plain, 1) && !R_HostWindowMode(plain, 1) &&
                  !R_HostEventHook(plain, on_window_event, NULL) && !R_HostMsaaSupported(plain, 4) &&
                  !R_HostCapturePending(plain) && !R_HostSizes(plain, NULL, NULL, NULL, NULL),
              "the optional ops are false when the platform has none");
        R_HostClose(plain);
    }
    R_RenderReset();

    /* An open host hands the extractor the interpolation's matrix lookup, so moving matrices keep their factors and the
     * frames glide. A host that closes takes it back, and another host's lookup is left alone. */
    check(R_RenderMatrixSampleUser() == NULL, "no lookup before a host opens");
    R_Host *glide = R_HostOpen(&host_fake_table, &config);
    check(glide != NULL, "a host opens for the lookup check");
    if (glide) {
        void *interp = R_RenderMatrixSampleUser();
        check(interp != NULL, "an open host sets the matrix lookup");
        float m0[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        float m1[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        m1[12] = 40.0f;
        const uintptr_t owner = 0x55;
        R_InterpGlobalReset();
        R_InterpGlobalBeginTick();
        R_InterpGlobalRecord(owner, R_INTERP_SIMPLE, 0, 0, 0x4321, m0, 0);
        R_InterpGlobalBeginTick();
        R_InterpGlobalRecord(owner, R_INTERP_SIMPLE, 0, 0, 0x4321, m1, 0);
        const int operand = 0;
        const uintptr_t cmd[2] = {0, (uintptr_t)&operand};
        R_HostGroupBegin(glide);
        R_FrameInterpMatrixBound(interp, cmd, 0x4321);
        R_NativeInterpFactor sample;
        check(R_FrameInterpMatrixSample(interp, &operand, &sample) && sample.moved && sample.curr[12] > sample.prev[12],
              "the lookup the host set gives a moving matrix a moved factor, so frames are interpolated");
        R_HostGroupEnd(glide);
        R_HostClose(glide);
        check(R_RenderMatrixSampleUser() == NULL, "a closed host takes the lookup back");
    }

    if (failures) {
        fprintf(stderr, "r_host: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("r_host: every call the frame loop needs is served by the fake platform");
    return EXIT_SUCCESS;
}
