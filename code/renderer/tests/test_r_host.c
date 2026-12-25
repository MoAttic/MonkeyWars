/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native host (renderer/r_host.h) on a fake platform. The frame is presented and read back.
 * Events, lifecycle, display, capture, picture settings and the stop text go through
 * the table. This test calls every host function once, which is the set a frame loop on the host can use. */
#include "r_host_fake.h"

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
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

    /* Nothing presented yet, so nothing reads back. */
    uint32_t pixels[4];
    check(!R_HostClosed(host), "a fresh host is open");
    check(!R_HostRead(host, pixels, 2, 2), "no picture, no read back");
    check(!R_HostCaptureFile(host, "none.ppm"), "no picture, no capture file");

    check(R_HostPresent(host) && host_fake.presents == 1, "the frame is shown");

    /* A picture read back is the last one presented, scaled to the size asked, bytes red green blue opaque. */
    check(R_HostRead(host, pixels, 2, 2) && host_fake.frees == 1, "the picture reads back and the capture is freed");
    unsigned char first[4];
    memcpy(first, &pixels[0], 4);
    check(first[0] == 1 && first[1] == 2 && first[2] == 3 && first[3] == 0xff, "the first pixel is the capture's");
    uint32_t big[16];
    check(R_HostRead(host, big, 4, 4), "the picture reads back at another size");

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

    /* The stop text goes to stderr and shows the last picture again. */
    const int presents = host_fake.presents;
    R_HostStopText(host, "STOPPED");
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

    /* A platform that cannot present closes the host. */
    R_Host *dying = R_HostOpen(&host_fake_table, &config);
    check(dying != NULL, "a host opens for the present check");
    if (dying) {
        R_HostSys refusing = host_fake_table;
        refusing.present = NULL;
        check(R_HostOpen(&refusing, &config) == NULL, "a table with no present is refused");
        R_HostClose(dying);
    }

    if (failures) {
        (void)fprintf(stderr, "r_host: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("r_host: every call the frame loop needs is served by the fake platform");
    return EXIT_SUCCESS;
}
