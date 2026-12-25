/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the plain policy headers of the platform: the frame ring, the prewarm budget and pace, the video rules
 * and the progress bar. Rates and sizes include odd ones (37 Hz, 984 Hz, 1337x777, 419x1999, 20000x10984). */
#include "sys/sys_frame_ring.h"
#include "sys/sys_prewarm_budget.h"
#include "sys/sys_prewarm_pace.h"
#include "sys/sys_progress_bar.h"
#include "sys/sys_video_policy.h"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    unsigned waits;
    unsigned releases;
    unsigned asks;
    void *last_waited;
    void *last_released;
    bool wait_result;
    bool done;
} Fences;

static bool fence_wait(void *context, void *fence) {
    Fences *f = context;
    ++f->waits;
    f->last_waited = fence;
    return f->wait_result;
}

static void fence_release(void *context, void *fence) {
    Fences *f = context;
    ++f->releases;
    f->last_released = fence;
}

static bool fence_signaled(void *context, void *fence) {
    Fences *f = context;
    (void)fence;
    ++f->asks;
    return f->done;
}

static void test_frame_ring(void) {
    Fences f = {.wait_result = true};
    const SysFrameRingOps ops = {fence_wait, fence_release, &f, fence_signaled};
    const SysFrameRingOps blind = {fence_wait, fence_release, &f, NULL};
    SysFrameRing ring = {{NULL, NULL}, 0};
    int fence_a = 0;
    int fence_b = 0;

    Test_Check(sys_frame_ring_ready(&ring, &ops), "an empty slot is ready");
    Test_Check(sys_frame_ring_begin(&ring, &ops) && f.waits == 0 && f.releases == 0, "an empty slot waits for nothing");
    Test_Check(f.asks == 0, "an empty slot asks nothing");

    sys_frame_ring_end(&ring, &fence_a);
    sys_frame_ring_end(&ring, &fence_b);
    Test_Check(ring.next == 0, "the ring wraps after its slots");
    Test_Check(!sys_frame_ring_ready(&ring, &ops) && f.asks == 1, "a pending fence is not ready");
    Test_Check(sys_frame_ring_ready(&ring, &blind), "a ring that cannot ask is ready");
    f.done = true;
    Test_Check(sys_frame_ring_ready(&ring, &ops), "a done fence is ready");

    f.wait_result = false;
    Test_Check(!sys_frame_ring_begin(&ring, &ops), "a failed wait is reported");
    Test_Check(f.last_waited == &fence_a && f.last_released == &fence_a, "the oldest fence goes first, even when lost");
    Test_Check(sys_frame_ring_begin(&ring, &ops) && f.releases == 1, "the freed slot is not released twice");

    sys_frame_ring_end(&ring, NULL);
    sys_frame_ring_clear(&ring, &ops);
    Test_Check(f.releases == 2 && f.last_released == &fence_b, "clear releases only the held fence");
    Test_Check(ring.next == 0 && !ring.slot[0] && !ring.slot[1], "clear rewinds the ring");
    sys_frame_ring_clear(&ring, &ops);
    Test_Check(f.releases == 2, "a second clear releases nothing");

    f.wait_result = true;
    for (unsigned i = 0; i < 984u; ++i) {
        Test_Check(sys_frame_ring_begin(&ring, &ops), "a cycling frame begins");
        sys_frame_ring_end(&ring, &fence_a);
    }
    sys_frame_ring_clear(&ring, &ops);
    Test_Check(f.releases == 2u + 984u, "every fence of a long run is released once");
}

static void test_prewarm_budget(void) {
    const uint64_t mib = UINT64_C(1024) * 1024u;
    Test_Check(sys_prewarm_may_continue(0, 0, UINT64_MAX), "an unknown limit bounds nothing");
    Test_Check(sys_prewarm_may_continue(100, 50, 50), "nothing taken yet");
    Test_Check(sys_prewarm_may_continue(100, 200, 10), "memory that shrank takes nothing");
    Test_Check(!sys_prewarm_may_continue(100, 100, 101), "no room at the start stops at the first byte taken");
    Test_Check(!sys_prewarm_may_continue(1, 100, 101), "a limit under the start stops");
    Test_Check(sys_prewarm_may_continue(300 * mib, 100 * mib, 200 * mib - 1u), "just under half of the room");
    Test_Check(!sys_prewarm_may_continue(300 * mib, 100 * mib, 200 * mib), "half of the room stops");
    Test_Check(!sys_prewarm_may_continue(101, 100, 101), "half of a one byte room is nothing");
    Test_Check(sys_prewarm_may_continue(UINT64_MAX, 0, UINT64_MAX / 2u - 1u), "the largest limit does not overflow");
    Test_Check(!sys_prewarm_may_continue(UINT64_MAX, 0, UINT64_MAX), "all of the largest limit is past half");

    Test_Check(sys_prewarm_tighter(0, 0) == 0, "no limit and no limit");
    Test_Check(sys_prewarm_tighter(0, 7) == 7 && sys_prewarm_tighter(7, 0) == 7, "a zero limit gives way");
    Test_Check(sys_prewarm_tighter(UINT64_MAX, 1) == 1 && sys_prewarm_tighter(1, UINT64_MAX) == 1, "the smaller wins");

    Test_Check(sys_prewarm_limit(0, 500, 0) == 0, "nothing known");
    Test_Check(sys_prewarm_limit(0, 500, 900) == 900, "the cgroup alone");
    Test_Check(sys_prewarm_limit(100, 500, 0) == 600, "the available memory past what is held");
    Test_Check(sys_prewarm_limit(100, 500, 550) == 550, "a tighter cgroup");
    Test_Check(sys_prewarm_limit(100, 500, UINT64_MAX) == 600, "a cgroup that says max");
}

static void test_prewarm_pace(void) {
    const uint64_t frame_37 = 1000000000ull / 37u;
    const uint64_t frame_984 = 1000000000ull / 984u;
    Test_Check(sys_prewarm_batch(0, 0, 0, 0) == 0, "nothing remains");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, 1, 1, 0) == 0, "nothing remains at any pace");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, 0, 0, 84) == 1, "a first frame carries one state");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, 0, 1, 84) == 84, "a frame that took no time carries the rest");
    Test_Check(sys_prewarm_batch(0, 1, 1, 84) == 1, "a zero step still moves");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, UINT64_MAX, 1, 84) == 1, "a very slow frame still moves");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, frame_37, 1, 84) == 1, "one state a frame at 37 Hz");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, frame_984, 1, 84) == 39, "39 states a step at 984 Hz");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, frame_984, 3, 84) == 84, "the batch is cut to what remains");
    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, 1, UINT32_MAX, UINT32_MAX) == UINT32_MAX,
               "the largest count fits 64 bits");

    Test_Check(sys_prewarm_out_of_time(0, 0, 0), "a zero budget is spent at once");
    Test_Check(!sys_prewarm_out_of_time(9, 10, 0), "a clock that went back is not out of time");
    Test_Check(!sys_prewarm_out_of_time(SYS_PREWARM_BUDGET_NS - 1u, 0, SYS_PREWARM_BUDGET_NS), "one short");
    Test_Check(sys_prewarm_out_of_time(SYS_PREWARM_BUDGET_NS, 0, SYS_PREWARM_BUDGET_NS), "on the budget");
    Test_Check(!sys_prewarm_out_of_time(UINT64_MAX - 1u, 0, UINT64_MAX), "the largest budget is not yet spent");
    Test_Check(sys_prewarm_out_of_time(UINT64_MAX, 0, UINT64_MAX), "the largest budget can be spent");
    Test_Check(!sys_prewarm_out_of_time(UINT64_MAX, UINT64_MAX, 1), "no time has passed at the end of the clock");
}

static void test_brightness_and_filters(void) {
    Test_Check(Sys_BrightnessValid(0.0f) && Sys_BrightnessValid(-0.0f), "black is valid");
    Test_Check(Sys_BrightnessValid(1.0f) && Sys_BrightnessValid(4.0f), "as drawn and the most are valid");
    Test_Check(!Sys_BrightnessValid(nextafterf(4.0f, 5.0f)), "just over the most");
    Test_Check(!Sys_BrightnessValid(-FLT_MIN) && !Sys_BrightnessValid(-1.0f), "negative");
    Test_Check(!Sys_BrightnessValid(NAN) && !Sys_BrightnessValid(INFINITY) && !Sys_BrightnessValid(-INFINITY),
               "not finite");
    Test_Check(!Sys_BrightnessValid(FLT_MAX), "huge");

    Test_Check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_POINT, R_TEXFILTER_HARDWARE) == R_TEXFILTER_POINT,
               "a hardware pass takes the player's filter");
    Test_Check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_POINT, R_TEXFILTER_THREE_POINT) ==
                   R_TEXFILTER_THREE_POINT,
               "a named filter is kept");
    Test_Check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_HARDWARE, UINT32_MAX) == UINT32_MAX,
               "an unknown pass filter passes through");

    Test_Check(!Sys_ScaleLinear(true, true) && !Sys_ScaleLinear(true, false), "a same size copy is not filtered");
    Test_Check(Sys_ScaleLinear(false, true) && !Sys_ScaleLinear(false, false), "a scaled copy follows the world");
}

static void check_fit(uint32_t source_width, uint32_t source_height, uint32_t window_width, uint32_t window_height) {
    Sys_PresentRect r = {0, 0, 0, 0};
    Test_Check(Sys_PresentFit(source_width, source_height, window_width, window_height, &r), "a real size fits");
    Test_Check(r.width >= 1 && r.height >= 1, "the picture has a pixel");
    Test_Check((uint64_t)r.x + r.width <= window_width && (uint64_t)r.y + r.height <= window_height,
               "the picture stays in the window");
    Test_Check(r.width == window_width || r.height == window_height, "one axis fills the window");
    Test_Check(r.x == (window_width - r.width) / 2 && r.y == (window_height - r.height) / 2, "centered");
}

static void test_present_fit(void) {
    static const uint32_t sizes[][2] = {{320, 240}, {1337, 777}, {419, 1999}, {20000, 10984},
                                        {1, 1},     {1, 10984},  {20000, 1},  {UINT32_MAX, UINT32_MAX}};
    const unsigned n = sizeof sizes / sizeof sizes[0];
    for (unsigned s = 0; s < n; ++s)
        for (unsigned w = 0; w < n; ++w)
            check_fit(sizes[s][0], sizes[s][1], sizes[w][0], sizes[w][1]);

    Sys_PresentRect r = {9, 9, 9, 9};
    Test_Check(!Sys_PresentFit(0, 1, 1, 1, &r) && !Sys_PresentFit(1, 0, 1, 1, &r), "an empty source");
    Test_Check(!Sys_PresentFit(1, 1, 0, 1, &r) && !Sys_PresentFit(1, 1, 1, 0, &r), "an empty window");
    Test_Check(r.x == 9 && r.y == 9 && r.width == 9 && r.height == 9, "a refusal leaves the rect");
    Test_Check(!Sys_PresentFit(1, 1, 1, 1, NULL), "no rect");

    Test_Check(Sys_PresentFit(320, 240, 1337, 777, &r), "wide window");
    Test_Check(r.x == 150 && r.y == 0 && r.width == 1036 && r.height == 777, "bars at the sides");
    Test_Check(Sys_PresentFit(320, 240, 419, 1999, &r), "tall window");
    Test_Check(r.x == 0 && r.y == 842 && r.width == 419 && r.height == 314, "bars above and below");
}

static void test_window_modes(void) {
    static const Sys_WindowMode modes[] = {SYS_WINDOW_WINDOWED, SYS_WINDOW_BORDERLESS, SYS_WINDOW_FULLSCREEN};
    for (unsigned i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        Sys_WindowPlan plan = {false, false};
        Test_Check(Sys_WindowPlanFor(modes[i], &plan), "a known mode has a plan");
        Test_Check(Sys_WindowModeOf(plan.fullscreen, plan.exclusive) == modes[i], "the plan reads back as its mode");
    }
    Sys_WindowPlan plan = {true, true};
    Sys_WindowMode unknown = SYS_WINDOW_WINDOWED;
    const int past_the_last = SYS_WINDOW_FULLSCREEN + 1;
    _Static_assert(sizeof unknown == sizeof past_the_last, "a window mode is int sized");
    memcpy(&unknown, &past_the_last, sizeof unknown); /* a value no enumerator names, as a broken setting holds */
    Test_Check(!Sys_WindowPlanFor(unknown, &plan), "an unknown mode is refused");
    Test_Check(plan.fullscreen && plan.exclusive, "a refusal leaves the plan");
    Test_Check(Sys_WindowModeOf(false, true) == SYS_WINDOW_WINDOWED, "a window is never exclusive");

    int w = -7;
    int h = -7;
    Test_Check(!Sys_ExclusiveModeSize(640, 480, 0, 777, &w, &h), "no desktop width");
    Test_Check(!Sys_ExclusiveModeSize(640, 480, 1337, 0, &w, &h), "no desktop height");
    Test_Check(!Sys_ExclusiveModeSize(640, 480, (uint32_t)INT32_MAX + 1u, 777, &w, &h), "a desktop past int");
    Test_Check(!Sys_ExclusiveModeSize(640, 480, 1337, UINT32_MAX, &w, &h), "a desktop past int high");
    Test_Check(w == -7 && h == -7, "a refusal leaves the size");
    Test_Check(Sys_ExclusiveModeSize(0, 0, 1337, 777, &w, &h) && w == 1337 && h == 777, "no size is the desktop");
    Test_Check(Sys_ExclusiveModeSize(UINT32_MAX, 419, 20000, 10984, &w, &h) && w == 20000 && h == 419,
               "each axis is cut on its own");
    Test_Check(Sys_ExclusiveModeSize(UINT32_MAX, UINT32_MAX, INT32_MAX, INT32_MAX, &w, &h) && w == INT32_MAX &&
                   h == INT32_MAX,
               "the largest desktop");
}

static void test_scaled_target(void) {
    uint32_t w = 9;
    uint32_t h = 9;
    Test_Check(Sys_ScaledTargetSize(1337, 777, 1.0, &w, &h) && w == 1337 && h == 777, "full scale");
    Test_Check(Sys_ScaledTargetSize(419, 1999, 0.5, &w, &h) && w == 210 && h == 1000, "halves round up");
    Test_Check(Sys_ScaledTargetSize(20000, 10984, 2.0, &w, &h) && w == 40000 && h == 21968, "double");
    Test_Check(Sys_ScaledTargetSize(1, 1, DBL_MIN, &w, &h) && w == 1 && h == 1, "never under a pixel");
    Test_Check(Sys_ScaledTargetSize(UINT32_MAX, 1, 1.0, &w, &h) && w == UINT32_MAX, "the largest width");

    w = 9;
    h = 9;
    Test_Check(!Sys_ScaledTargetSize(UINT32_MAX, 1, 2.0, &w, &h), "a width past 32 bits");
    Test_Check(!Sys_ScaledTargetSize(1, UINT32_MAX, 2.0, &w, &h), "a height past 32 bits");
    Test_Check(!Sys_ScaledTargetSize(0, 777, 1.0, &w, &h) && !Sys_ScaledTargetSize(1337, 0, 1.0, &w, &h),
               "an empty swapchain");
    Test_Check(!Sys_ScaledTargetSize(1337, 777, 0.0, &w, &h) && !Sys_ScaledTargetSize(1337, 777, -1.0, &w, &h),
               "no or negative scale");
    Test_Check(!Sys_ScaledTargetSize(1337, 777, (double)NAN, &w, &h), "NaN scale");
    Test_Check(!Sys_ScaledTargetSize(1337, 777, (double)INFINITY, &w, &h), "infinite scale");
    Test_Check(!Sys_ScaledTargetSize(1337, 777, -(double)INFINITY, &w, &h), "negative infinite scale");
    Test_Check(w == 9 && h == 9, "a refusal leaves the size");
}

static void test_progress_clamp_and_bar(void) {
    Test_Check(sys_progress_clamp(NAN) == 0.0f && sys_progress_clamp(-INFINITY) == 0.0f, "nothing");
    Test_Check(sys_progress_clamp(-1.0f) == 0.0f && sys_progress_clamp(0.0f) == 0.0f, "empty");
    Test_Check(sys_progress_clamp(INFINITY) == 1.0f && sys_progress_clamp(FLT_MAX) == 1.0f, "full");
    Test_Check(sys_progress_clamp(0.5f) == 0.5f, "half");

    const SysBarRect track = {10, 20, 420, 20};
    const SysProgressBar half = sys_progress_bar(track, 0.5f);
    Test_Check(half.fill.x == 14 && half.fill.y == 24 && half.fill.width == 206 && half.fill.height == 12,
               "a half filled bar");
    Test_Check(sys_progress_bar(track, NAN).fill.width == 0, "NaN fills nothing");
    Test_Check(sys_progress_bar(track, 2.0f).fill.width == 412, "over full stops at the border");

    uint32_t last = 0;
    for (unsigned i = 0; i <= 984u; ++i) {
        const uint32_t width = sys_progress_bar(track, (float)i / 984.0f).fill.width;
        Test_Check(width >= last && width <= 412u, "the fill only grows");
        last = width;
    }
    Test_Check(last == 412u, "the last step is full");

    Test_Check(sys_progress_bar((SysBarRect){0, 0, 0, 0}, 1.0f).fill.width == 0, "an empty track");
    Test_Check(sys_progress_bar((SysBarRect){0, 0, 2, 10}, 1.0f).fill.width == 0 &&
                   sys_progress_bar((SysBarRect){0, 0, 4, 10}, 1.0f).fill.width == 0,
               "too narrow for a fill");
    Test_Check(sys_progress_bar((SysBarRect){0, 0, 100, 2}, 1.0f).fill.height == 0, "too low for a fill");
    const SysProgressBar thin = sys_progress_bar((SysBarRect){-5, -5, 3, 3}, 1.0f);
    Test_Check(thin.fill.x == -4 && thin.fill.y == -4 && thin.fill.width == 1 && thin.fill.height == 1,
               "the smallest fill, off the target");
    Test_Check(sys_progress_bar((SysBarRect){0, 0, UINT32_MAX, 10}, 1.0f).fill.width == UINT32_MAX - 4u,
               "the widest track");
}

static void test_boot_track(void) {
    static const uint32_t sizes[][2] = {{1337, 777}, {419, 1999}, {20000, 10984}, {1, 1},
                                        {119, 9},    {120, 10},   {121, 11},      {UINT32_MAX, 777}};
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const uint32_t width = sizes[i][0];
        const uint32_t height = sizes[i][1];
        const SysBarRect t = sys_progress_boot_track(width, height);
        Test_Check(t.width >= 1 && t.width <= width && t.height >= 1 && t.height <= height, "the track has a size");
        Test_Check(t.x >= 0 && (uint64_t)t.x + t.width <= width, "inside across");
        Test_Check(t.y >= 0 && (uint64_t)t.y + t.height <= height, "inside down");
    }
    const SysBarRect wide = sys_progress_boot_track(20000, 10984);
    Test_Check(wide.x == 1100 && wide.width == 17800 && wide.height == 274 && wide.y == 10161, "the large target");
    const SysBarRect narrow = sys_progress_boot_track(100, 8);
    Test_Check(narrow.x == 0 && narrow.y == 0 && narrow.width == 100 && narrow.height == 8, "a tiny target is filled");
    Test_Check(sys_progress_boot_track(0, 777).width == 0 && sys_progress_boot_track(1337, 0).height == 0,
               "an empty target has no track");
}

int main(void) {
    test_frame_ring();
    test_prewarm_budget();
    test_prewarm_pace();
    test_brightness_and_filters();
    test_present_fit();
    test_window_modes();
    test_scaled_target();
    test_progress_clamp_and_bar();
    test_boot_track();
    return 0;
}
