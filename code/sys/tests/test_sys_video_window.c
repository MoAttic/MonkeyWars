/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GPU path's report window (sys/sys_video_window.h): it is due only after its stretch of wall time and only with
 * something drawn or shown, it averages per draw and per swapchain image, a report starts the next stretch, and a
 * clock that goes back or a short buffer never overruns. */
#include "sys/sys_video_window.h"
#include <stdio.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static int near(double a, double b) { return (a > b ? a - b : b - a) < 1e-9; }

int main(void) {
    const uint64_t second = 1000000000ull;
    SysVideoWindow window = {0};
    check(!sys_video_window_due(&window, 100 * second), "an empty window is never due");

    SysVideoFrame frame = {.passes = 300,
                           .batches = 300,
                           .triangles = 9000,
                           .pipeline_binds = 4,
                           .sampler_binds = 20,
                           .uniform_pushes = 310,
                           .state_sets = 300,
                           .upload_bytes = 2048,
                           .ring_ns = 1000000,
                           .acquire_ns = 2000000,
                           .targets_ns = 0,
                           .encode_ns = 3000000,
                           .submit_ns = 4000000};
    sys_video_window_frame(&window, second, &frame);
    check(window.start_ns == second, "the first event starts the stretch");
    check(!sys_video_window_due(&window, second + SYS_VIDEO_WINDOW_NS - 1u), "not due before the stretch ends");
    check(sys_video_window_due(&window, second + SYS_VIDEO_WINDOW_NS), "due when the stretch has run its length");
    check(!sys_video_window_due(&window, second - 1u), "a clock that went back is not due");

    frame.passes = 100;
    sys_video_window_frame(&window, 2 * second, &frame);
    sys_video_window_swap(&window, 2 * second, 10000000u);
    sys_video_window_swap(&window, 2 * second, 30000000u);
    sys_video_window_swap(&window, 2 * second, 20000000u);
    check(window.frames == 2 && window.swaps == 3, "draws and swapchain frames are counted apart");
    check(window.sum.passes == 400, "per draw counts add up");
    check(near(sys_video_window_avg(window.sum.passes, window.frames), 200.0), "the average is per draw");
    check(near(sys_video_window_avg(window.swap_wait_ns, window.swaps), 20000000.0), "the image wait is per image");
    check(near(sys_video_window_avg(5, 0), 0.0), "no draws average to zero");

    char text[1024];
    const size_t length = sys_video_window_report(&window, second + 5 * second, text, sizeof text);
    check(length == strlen(text) && length > 0, "the report length is the text length");
    check(strstr(text, "2 draws") != NULL, "the report names the draws");
    check(strstr(text, "3 swapchain frames") != NULL, "the report names the swapchain frames");
    check(strstr(text, "present wait 20.00 ms each") != NULL, "the report names the mean present wait");
    check(strstr(text, "200.0 passes") != NULL, "the report names the mean passes");
    check(window.frames == 0 && window.swaps == 0 && window.sum.passes == 0, "a report clears the totals");
    check(window.start_ns == 6 * second, "a report starts the next stretch where it ended");

    SysVideoWindow shown = {0};
    sys_video_window_swap(&shown, second, 5);
    check(sys_video_window_due(&shown, second + SYS_VIDEO_WINDOW_NS), "swapchain frames alone make a report due");
    char tiny[16];
    const size_t cut = sys_video_window_report(&shown, 7 * second, tiny, sizeof tiny);
    check(cut == sizeof tiny - 1u && tiny[cut] == '\0', "a short buffer is cut and ended");
    check(sys_video_window_report(&shown, 8 * second, NULL, 0) == 0u, "no buffer writes nothing");

    SysVideoWindow zero = {0};
    sys_video_window_swap(&zero, 0, 0);
    check(zero.start_ns == 1u, "a clock at zero still starts a stretch");

    if (failures) {
        (void)fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    puts("sys_video_window ok");
    return 0;
}
