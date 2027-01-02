/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The presentation contract of the native backend, run on a CPU model of the target: every frame the backend presents
 * writes every pixel once, and no pass leaves a clip behind for the next pass or the next frame. A Trials menu frame
 * draws its 3D preview in a scissored pass, the case a capture tool shows as a slice of the screen. */
#include "renderer/r_present.h"
#include "test_check.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t kUnwritten = 0xDEADBEEFu, kCleared = 0xFF000000u, kPreview = 0xFF00FF00u, kPanel = 0xFF0000FFu;

/* Runs the frame the way the backend does: resolve each pass, clear on load, fill the pass rectangle. */
static void run_frame(const R_Pass *passes, size_t count, uint32_t w, uint32_t h, uint32_t *target,
                      const uint32_t *fills) {
    for (size_t p = 0; p < count; ++p) {
        R_PassTarget t;
        R_ResolvePassTarget(&passes[p], p, w, h, &t);
        if (t.clear_color)
            for (size_t i = 0; i < (size_t)w * h; ++i)
                target[i] = kCleared;
        const int32_t x0 = t.scissor_x, y0 = t.scissor_y;
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w; ++x)
                if ((int32_t)x >= x0 && (int32_t)x < x0 + (int32_t)t.scissor_w && (int32_t)y >= y0 &&
                    (int32_t)y < y0 + (int32_t)t.scissor_h)
                    target[(size_t)y * w + x] = fills[p];
    }
}

static size_t count_value(const uint32_t *target, size_t n, uint32_t value) {
    size_t c = 0;
    for (size_t i = 0; i < n; ++i)
        c += target[i] == value;
    return c;
}

/* Huge, odd and tall targets: the whole viewport covers the whole target exactly, a scissor past it clamps to it, and a
 * fractional viewport covers the pixels whose centre it holds. */
static void check_odd_sizes(void) {
    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const uint32_t w = sizes[s][0], h = sizes[s][1];
        const R_Viewport whole = {0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f, true};
        R_Scissor cover;
        Test_Check(R_ViewportCover(&whole, &cover) && cover.x == 0 && cover.y == 0 && cover.width == w &&
                       cover.height == h,
                   "the whole viewport covers the whole target");
        R_Pass pass;
        R_PassInit(&pass);
        pass.viewport = whole;
        pass.scissor = (R_Scissor){.enabled = true, .x = -7, .y = -7, .width = w + 100u, .height = h + 100u};
        R_PassTarget t;
        R_ResolvePassTarget(&pass, 1, w, h, &t);
        Test_Check(t.scissor_x == 0 && t.scissor_y == 0 && t.scissor_w == w && t.scissor_h == h &&
                       t.viewport_w == (float)w && t.viewport_h == (float)h,
                   "an oversized scissor clamps to the odd target");
        const R_Viewport part = {0.25f, 0.75f, (float)w - 0.5f, (float)h - 1.0f, 0.0f, 1.0f, true};
        Test_Check(R_ViewportCover(&part, &cover) && cover.x == 0 && cover.y == 1 && cover.width == w &&
                       cover.height == h - 1u,
                   "a fractional viewport covers the pixels whose centre it holds");
    }
}

/* Broken input never reaches the device: NaN and infinity have no cover and resolve as no viewport, and NULL is a
 * no-op. */
static void check_refusals(void) {
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        R_Viewport view = {0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f, true};
        view.width = bad[i];
        R_Scissor cover = {.x = 7};
        Test_Check(!R_ViewportCover(&view, &cover) && cover.x == 7, "a viewport that is not finite has no cover");
        R_Pass pass;
        R_PassInit(&pass);
        pass.viewport = view;
        R_PassTarget t;
        R_ResolvePassTarget(&pass, 1, 640, 480, &t);
        Test_Check(t.viewport_w == 640.0f && t.viewport_h == 480.0f && t.viewport_x == 0.0f,
                   "a viewport that is not finite resolves as none");
    }
    R_Scissor out = {.x = 3};
    const R_Viewport huge = {0.0f, 0.0f, 3.0e9f, 1.0f, 0.0f, 1.0f, true};
    Test_Check(!R_ViewportCover(&huge, &out) && !R_ViewportCover(NULL, &out) && out.x == 3,
               "a viewport past a scissor, or none, is refused");
    Test_Check(!R_ViewportCover(&huge, NULL), "no result has no cover");
    R_PassTarget t = {.scissor_w = 9};
    R_ResolvePassTarget(NULL, 0, 640, 480, &t);
    Test_Check(t.scissor_w == 0 && !t.clear_color, "no pass resolves to nothing");
    R_Pass pass;
    R_PassInit(&pass);
    R_ResolvePassTarget(&pass, 0, 640, 480, NULL);
}

int main(void) {
    const uint32_t w = 64, h = 48;
    const size_t n = (size_t)w * h;
    uint32_t *target = malloc(n * sizeof(*target));
    Test_Check(target != NULL, "target allocates");

    /* The Trials frame: a scissored preview pass with no clear flags, then a full panel pass that sets no scissor. */
    R_Pass frame[2];
    R_PassInit(&frame[0]);
    frame[0].clear_flags = R_CLEAR_NONE;
    frame[0].scissor = (R_Scissor){.enabled = true, .x = 8, .y = 6, .width = 20, .height = 10};
    R_PassInit(&frame[1]);
    frame[1].clear_flags = R_CLEAR_NONE;
    const uint32_t fills[2] = {kPreview, kPanel};

    for (size_t i = 0; i < n; ++i)
        target[i] = kUnwritten;
    run_frame(frame, 1, w, h, target, fills);
    Test_Check(count_value(target, n, kUnwritten) == 0, "a scissored first pass leaves no pixel unwritten");
    Test_Check(count_value(target, n, kPreview) == 200, "the preview fills only its scissor");
    Test_Check(count_value(target, n, kCleared) == n - 200, "the rest of the first pass is cleared");

    for (size_t i = 0; i < n; ++i)
        target[i] = kUnwritten;
    run_frame(frame, 2, w, h, target, fills);
    Test_Check(count_value(target, n, kUnwritten) == 0, "the full frame writes every pixel");
    Test_Check(count_value(target, n, kPanel) == n, "a pass without a scissor covers the whole target");

    /* The scissor never leaves the target, and a pass never inherits the clip of the pass before it. */
    R_Pass wide;
    R_PassInit(&wide);
    wide.scissor = (R_Scissor){.enabled = true, .x = -5, .y = -5, .width = 500, .height = 500};
    R_PassTarget t;
    R_ResolvePassTarget(&wide, 1, w, h, &t);
    Test_Check(t.scissor_x == 0 && t.scissor_y == 0 && t.scissor_w == w && t.scissor_h == h,
               "an oversized scissor clamps to the target");
    R_Pass off;
    R_PassInit(&off);
    R_ResolvePassTarget(&off, 2, w, h, &t);
    Test_Check(t.scissor_x == 0 && t.scissor_y == 0 && t.scissor_w == w && t.scissor_h == h,
               "a pass without a scissor resolves to the whole target");
    Test_Check(t.viewport_w == (float)w && t.viewport_h == (float)h, "a pass without a viewport resolves to the whole target");

    R_Pass beyond;
    R_PassInit(&beyond);
    beyond.scissor = (R_Scissor){.enabled = true, .x = 1000, .y = 1000, .width = 8, .height = 8};
    R_ResolvePassTarget(&beyond, 1, w, h, &t);
    Test_Check(t.scissor_w == 0 && t.scissor_h == 0, "a scissor wholly outside the target is empty");

    /* The first pass clears even when it asks for no clear, and keeps an opaque alpha for a composited capture. */
    R_Pass quiet;
    R_PassInit(&quiet);
    R_ResolvePassTarget(&quiet, 0, w, h, &t);
    Test_Check(t.clear_color && t.clear_depth, "the first pass always clears color and depth");
    Test_Check(t.color[3] == 1.0f, "an unrequested clear color is opaque");
    R_ResolvePassTarget(&quiet, 1, w, h, &t);
    Test_Check(!t.clear_color && !t.clear_depth, "a later pass keeps what the earlier passes drew");
    free(target);

    /* Two stacked panes of one reference surface, mapped the way the game and the HUD map them, on several targets:
     * the cover ends at the whole pixels nearest to the pane, the panes leave no row out and share none, and a pane the full
     * width of the reference covers the full width of the target. */
    static const uint32_t sizes[][2] = {{640, 480}, {1920, 1080}, {2560, 1080}, {3440, 1440}, {1000, 777}};
    const float ref_w = 284.0f, ref_h = 222.0f, pane_h = 109.5f;
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const uint32_t tw = sizes[s][0], th = sizes[s][1];
        const float sx = (float)tw / ref_w, sy = (float)th / ref_h;
        R_Scissor cover[2];
        for (int pane = 0; pane < 2; ++pane) {
            const R_Viewport view = {.x = 0.0f,
                                     .y = (float)pane * pane_h * sy,
                                     .width = ref_w * sx,
                                     .height = pane_h * sy,
                                     .max_depth = 1.0f,
                                     .enabled = true};
            Test_Check(R_ViewportCover(&view, &cover[pane]), "a pane has a cover");
            Test_Check(cover[pane].enabled, "a cover is an enabled scissor");
            const int32_t right = cover[pane].x + (int32_t)cover[pane].width;
            const int32_t bottom = cover[pane].y + (int32_t)cover[pane].height;
            Test_Check(fabsf((float)cover[pane].x - view.x) <= 0.51f && fabsf((float)cover[pane].y - view.y) <= 0.51f &&
                           fabsf((float)right - (view.x + view.width)) <= 0.51f &&
                           fabsf((float)bottom - (view.y + view.height)) <= 0.51f,
                       "every edge of the cover is the whole pixel nearest to the pane's");
            R_Pass world;
            R_PassInit(&world);
            world.viewport = view;
            world.scissor = cover[pane];
            R_ResolvePassTarget(&world, 1, tw, th, &t);
            Test_Check(t.scissor_x == 0 && t.scissor_w == tw, "a full width pane covers the full target width");
        }
        Test_Check(cover[0].y + (int32_t)cover[0].height == cover[1].y, "stacked panes leave no row out and share none");
    }
    R_Scissor unchanged = {.x = 7};
    R_Viewport empty = {.x = 0.0f, .y = 0.0f, .width = 0.0f, .height = 4.0f, .enabled = true};
    Test_Check(!R_ViewportCover(&empty, &unchanged) && unchanged.x == 7, "an empty viewport has no cover");
    empty.width = 4.0f;
    empty.enabled = false;
    Test_Check(!R_ViewportCover(&empty, &unchanged), "a disabled viewport has no cover");
    check_odd_sizes();
    check_refusals();
    return 0;
}
