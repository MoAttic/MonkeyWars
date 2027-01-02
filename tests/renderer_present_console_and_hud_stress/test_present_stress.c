/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile inputs for renderer/r_present.h: viewport cover at the edges of the scissor
 * range, pass targets on odd, huge and empty targets, letterboxed and pillarboxed views and the
 * split screen rectangles of one to four views.
 */
#include "qcommon/com_surface.h"
#include "renderer/r_present.h"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint32_t k_sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
enum { SIZE_COUNT = 4 };

static R_Viewport view_of(float x, float y, float w, float h) {
    return (R_Viewport){x, y, w, h, 0.0f, 1.0f, true};
}

static void check_refused(R_Viewport view, const char *what) {
    const R_Scissor sentinel = {-7, -8, 9u, 10u, false};
    R_Scissor out = sentinel;
    Test_Check(!R_ViewportCover(&view, &out), what);
    Test_Check(out.x == sentinel.x && out.y == sentinel.y && out.width == sentinel.width &&
                   out.height == sentinel.height && out.enabled == sentinel.enabled,
               "a refused viewport leaves the scissor untouched");
}

static void cover_refusals(void) {
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        check_refused(view_of(bad[i], 0.0f, 1.0f, 1.0f), "a non finite x is refused");
        check_refused(view_of(0.0f, bad[i], 1.0f, 1.0f), "a non finite y is refused");
        check_refused(view_of(0.0f, 0.0f, bad[i], 1.0f), "a non finite width is refused");
        check_refused(view_of(0.0f, 0.0f, 1.0f, bad[i]), "a non finite height is refused");
    }
    const float empty[] = {0.0f, -0.0f, -1.0f, -FLT_MAX};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i) {
        check_refused(view_of(0.0f, 0.0f, empty[i], 1.0f), "an empty or negative width is refused");
        check_refused(view_of(0.0f, 0.0f, 1.0f, empty[i]),
                      "an empty or negative height is refused");
    }
    R_Viewport disabled = view_of(0.0f, 0.0f, 1.0f, 1.0f);
    disabled.enabled = false;
    check_refused(disabled, "a disabled viewport is refused");
    check_refused(view_of(FLT_MAX, 0.0f, 1.0f, 1.0f), "an origin past the range is refused");
    check_refused(view_of(0.0f, -FLT_MAX, 1.0f, 1.0f), "an origin below the range is refused");
    check_refused(view_of(0.0f, 0.0f, FLT_MAX, 1.0f), "an edge past the range is refused");
    check_refused(view_of(2147483648.0f, 0.0f, 1.0f, 1.0f), "an origin of 2^31 is refused");
    check_refused(view_of(-1500000000.0f, 0.0f, 3000000000.0f, 1.0f),
                  "a span wider than 2^31 is refused");
    R_Scissor out;
    const R_Viewport good = view_of(0.0f, 0.0f, 1.0f, 1.0f);
    Test_Check(!R_ViewportCover(NULL, &out) && !R_ViewportCover(&good, NULL),
               "missing arguments are refused");
}

static void cover_rounding(void) {
    R_Scissor out;
    R_Viewport view = view_of(-2147483648.0f, 0.0f, 1024.0f, 1.0f);
    Test_Check(R_ViewportCover(&view, &out) && out.x == INT32_MIN && out.width == 1024u,
               "the lowest origin covers");
    view = view_of(FLT_MIN, FLT_MIN, FLT_MIN, FLT_MIN);
    Test_Check(R_ViewportCover(&view, &out) && out.x == 0 && out.width == 1u && out.height == 1u,
               "the smallest view at the origin touches one pixel");
    view = view_of(-0.5f, 0.25f, 1.0f, 0.5f);
    Test_Check(R_ViewportCover(&view, &out) && out.x == -1 && out.width == 1u && out.y == 0 &&
                   out.height == 1u,
               "a fractional view covers the pixels whose centre it holds");
}

static void check_inside(const R_PassTarget *t, uint32_t width, uint32_t height) {
    Test_Check(t->scissor_x >= 0 && t->scissor_y >= 0, "the scissor starts inside the target");
    Test_Check((uint64_t)(uint32_t)t->scissor_x + t->scissor_w <= width &&
                   (uint64_t)(uint32_t)t->scissor_y + t->scissor_h <= height,
               "the scissor never leaves the target");
    Test_Check((t->scissor_w == 0u) == (t->scissor_h == 0u),
               "an empty scissor is empty on both axes");
}

static void scissor_clamps(void) {
    const int32_t origins[] = {INT32_MIN, -20000, -1, 0, 1, 776, 19999, 20000, INT32_MAX};
    const uint32_t spans[] = {0u, 1u, 777u, (uint32_t)INT32_MAX, UINT32_MAX};
    const uint32_t targets[][2] = {{0, 0},      {1, 1},         {1337, 777},
                                   {419, 1999}, {20000, 10984}, {UINT32_MAX, UINT32_MAX}};
    for (size_t t = 0; t < sizeof targets / sizeof targets[0]; ++t)
        for (size_t o = 0; o < sizeof origins / sizeof origins[0]; ++o)
            for (size_t s = 0; s < sizeof spans / sizeof spans[0]; ++s) {
                R_Pass pass = {0};
                pass.scissor = (R_Scissor){origins[o], origins[o], spans[s], spans[s], true};
                R_PassTarget out;
                R_ResolvePassTarget(&pass, 1, targets[t][0], targets[t][1], &out);
                check_inside(&out, targets[t][0], targets[t][1]);
                const int64_t end = (int64_t)origins[o] + (int64_t)spans[s];
                const int64_t lo = origins[o] > 0 ? origins[o] : 0;
                const int64_t hi = end < (int64_t)targets[t][0] ? end : (int64_t)targets[t][0];
                Test_Check(out.scissor_w == (hi > lo && out.scissor_h ? (uint32_t)(hi - lo) : 0u),
                           "the clamped width is the overlap of scissor and target");
            }
}

static void pass_targets(void) {
    R_PassTarget out;
    memset(&out, 0x5a, sizeof out);
    R_ResolvePassTarget(NULL, 0, 640, 360, &out);
    Test_Check(!out.clear_color && !out.clear_depth && out.scissor_w == 0u &&
                   out.viewport_w == 0.0f,
               "no pass resolves to nothing");
    R_Pass pass = {0};
    R_ResolvePassTarget(&pass, 0, 640, 360, NULL);
    pass.clear_color[0] = 0.5f;
    R_ResolvePassTarget(&pass, 0, 0, 0, &out);
    Test_Check(out.clear_color && out.clear_depth && out.scissor_w == 0u && out.viewport_w == 0.0f,
               "the first pass of an empty target still clears");
    Test_Check(out.color[0] == 0.0f && out.color[3] == 1.0f,
               "a pass that asks no clear color clears to black");
    R_ResolvePassTarget(&pass, SIZE_MAX, 640, 360, &out);
    Test_Check(!out.clear_color && !out.clear_depth,
               "a later pass clears nothing it did not ask for");
    pass.clear_flags = UINT32_MAX;
    R_ResolvePassTarget(&pass, 3, 640, 360, &out);
    Test_Check(out.clear_color && out.clear_depth && out.color[0] == 0.5f,
               "unknown clear bits change nothing");

    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t field = 0; field < 6; ++field)
        for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
            pass.viewport = view_of(1.0f, 2.0f, 3.0f, 4.0f);
            float *const fields[6] = {&pass.viewport.x,         &pass.viewport.y,
                                      &pass.viewport.width,     &pass.viewport.height,
                                      &pass.viewport.min_depth, &pass.viewport.max_depth};
            *fields[field] = bad[i];
            R_ResolvePassTarget(&pass, 1, 419, 1999, &out);
            Test_Check(out.viewport_x == 0.0f && out.viewport_w == 419.0f &&
                           out.viewport_h == 1999.0f && out.min_depth == 0.0f &&
                           out.max_depth == 1.0f,
                       "a viewport that is not finite falls back to the whole target");
        }
}

/* A 4:3 picture fitted into a target: pillarboxed when the target is wider, letterboxed when it is
 * taller. */
static R_Viewport fit_four_three(uint32_t width, uint32_t height) {
    const float w = (float)width, h = (float)height;
    const float fit_w = w * 3.0f > h * 4.0f ? h * 4.0f / 3.0f : w;
    const float fit_h = w * 3.0f > h * 4.0f ? h : w * 3.0f / 4.0f;
    return view_of((w - fit_w) * 0.5f, (h - fit_h) * 0.5f, fit_w, fit_h);
}

static void fitted_views(void) {
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        const uint32_t width = k_sizes[i][0], height = k_sizes[i][1];
        R_Pass pass = {0};
        pass.viewport = fit_four_three(width, height);
        Test_Check(R_ViewportCover(&pass.viewport, &pass.scissor), "a fitted view has a cover");
        R_PassTarget out;
        R_ResolvePassTarget(&pass, 0, width, height, &out);
        check_inside(&out, width, height);
        Test_Check(out.clear_color && out.clear_depth,
                   "the bars of a fitted view are cleared by the first pass");
        Test_Check(out.viewport_x == pass.viewport.x && out.viewport_w == pass.viewport.width,
                   "the fitted viewport reaches the device unchanged");
        const float right = pass.viewport.x + pass.viewport.width;
        const float bottom = pass.viewport.y + pass.viewport.height;
        Test_Check(fabsf((float)out.scissor_x - pass.viewport.x) <= 0.51f &&
                       fabsf((float)out.scissor_x + (float)out.scissor_w - right) <= 0.51f,
                   "the scissor ends at the columns nearest to the fitted width");
        Test_Check(fabsf((float)out.scissor_y - pass.viewport.y) <= 0.51f &&
                       fabsf((float)out.scissor_y + (float)out.scissor_h - bottom) <= 0.51f,
                   "the scissor ends at the rows nearest to the fitted height");
    }
}

static bool holds(const R_PassTarget *t, uint32_t x, uint32_t y) {
    return x >= (uint32_t)t->scissor_x && x - (uint32_t)t->scissor_x < t->scissor_w &&
           y >= (uint32_t)t->scissor_y && y - (uint32_t)t->scissor_y < t->scissor_h;
}

static void split_screens(void) {
    for (size_t i = 0; i < SIZE_COUNT; ++i)
        for (int count = 1; count <= 4; ++count) {
            const uint32_t width = k_sizes[i][0], height = k_sizes[i][1];
            const Com_SurfaceDivision spec = {
                .width = (float)width,
                .height = (float)height,
                .ideal_cell_aspect = 4.0f / 3.0f,
                /* Four players take the classic two by two on every surface. */
                .columns = count == 4 ? 2 : 0,
                .count = count};
            Com_ViewRect rects[4];
            Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK,
                       "the surface divides");
            R_PassTarget targets[4];
            for (int v = 0; v < count; ++v) {
                R_Pass pass = {0};
                pass.viewport =
                    view_of(rects[v].left, rects[v].top, rects[v].width, rects[v].height);
                Test_Check(R_ViewportCover(&pass.viewport, &pass.scissor),
                           "a split view has a cover");
                R_ResolvePassTarget(&pass, (size_t)v, width, height, &targets[v]);
                check_inside(&targets[v], width, height);
                Test_Check(targets[v].scissor_w > 0u && targets[v].clear_color == (v == 0),
                           "every view draws somewhere and only the first pass clears");
            }
            if (count == 3)
                continue; /* one cell of the grid of three views stays empty */
            /* A target of one pixel holds no pixel for each view, so its views share that one. */
            const int most = width > 1u ? 1 : count;
            enum { STEPS = 101 };
            for (uint32_t sy = 0; sy <= STEPS; ++sy)
                for (uint32_t sx = 0; sx <= STEPS; ++sx) {
                    const uint32_t x = (uint32_t)((uint64_t)(width - 1u) * sx / STEPS);
                    const uint32_t y = (uint32_t)((uint64_t)(height - 1u) * sy / STEPS);
                    int covered = 0;
                    for (int v = 0; v < count; ++v)
                        covered += holds(&targets[v], x, y) ? 1 : 0;
                    Test_Check(covered > 0 && covered <= most, "every sampled pixel is in one split view");
                }
            /* The pixels on both sides of the middle, where neighbouring cells meet. */
            const uint32_t xs[] = {width / 2u > 0u ? width / 2u - 1u : 0u,
                                   width / 2u < width ? width / 2u : 0u};
            const uint32_t ys[] = {height / 2u > 0u ? height / 2u - 1u : 0u,
                                   height / 2u < height ? height / 2u : 0u};
            for (size_t a = 0; a < 2; ++a)
                for (size_t b = 0; b < 2; ++b) {
                    int covered = 0;
                    for (int v = 0; v < count; ++v)
                        covered += holds(&targets[v], xs[a], ys[b]) ? 1 : 0;
                    Test_Check(covered > 0 && covered <= most, "split views meet with no seam and no shared pixel");
                }
        }
}

int main(void) {
    cover_refusals();
    cover_rounding();
    scissor_clamps();
    pass_targets();
    fitted_views();
    split_screens();
    puts("renderer present stress ok");
    return 0;
}
