/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The presentation contract of the native backend, run on a CPU model of the target: every frame the backend presents
 * writes every pixel once, and no pass leaves a clip behind for the next pass or the next frame. A Trials menu frame
 * draws its 3D preview in a scissored pass, the case a capture tool shows as a slice of the screen. */
#include "renderer/r_present.h"
#include "test_check.h"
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
    return 0;
}
