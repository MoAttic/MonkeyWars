/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_present.h"
#include <math.h>
#include <string.h>

static int64_t clamp_edge(int64_t edge, uint32_t limit) {
    if (edge < 0)
        return 0;
    return edge > (int64_t)limit ? (int64_t)limit : edge;
}

bool R_ViewportCover(const R_Viewport *viewport, R_Scissor *out) {
    if (!viewport || !out || !viewport->enabled || !isfinite(viewport->x) || !isfinite(viewport->y) ||
        !isfinite(viewport->width) || !isfinite(viewport->height) || !(viewport->width > 0.0f) ||
        !(viewport->height > 0.0f))
        return false;
    const double x0 = floor((double)viewport->x), y0 = floor((double)viewport->y);
    const double x1 = ceil((double)viewport->x + (double)viewport->width);
    const double y1 = ceil((double)viewport->y + (double)viewport->height);
    if (x0 < (double)INT32_MIN || y0 < (double)INT32_MIN || x1 > (double)INT32_MAX || y1 > (double)INT32_MAX)
        return false;
    if (x1 - x0 > (double)INT32_MAX || y1 - y0 > (double)INT32_MAX)
        return false;
    *out = (R_Scissor){.x = (int32_t)x0,
                       .y = (int32_t)y0,
                       .width = (uint32_t)(x1 - x0),
                       .height = (uint32_t)(y1 - y0),
                       .enabled = true};
    return true;
}

static bool viewport_finite(const R_Viewport *viewport) {
    return isfinite(viewport->x) && isfinite(viewport->y) && isfinite(viewport->width) && isfinite(viewport->height) &&
           isfinite(viewport->min_depth) && isfinite(viewport->max_depth);
}

void R_ResolvePassTarget(const R_Pass *pass, size_t index, uint32_t width, uint32_t height, R_PassTarget *out) {
    if (!out)
        return;
    memset(out, 0, sizeof(*out));
    if (!pass)
        return;
    /* The first pass owns the whole target: a frame that skips the clear presents what the last frame, or nothing at
     * all, left behind outside the region its passes drew. */
    const bool first = index == 0;
    const bool clears_color = ((uint32_t)pass->clear_flags & (uint32_t)R_CLEAR_COLOR) != 0;
    out->clear_color = first || clears_color;
    out->clear_depth = first || ((uint32_t)pass->clear_flags & (uint32_t)R_CLEAR_DEPTH) != 0;
    if (clears_color) {
        memcpy(out->color, pass->clear_color, sizeof(out->color));
    } else {
        out->color[3] = 1.0f;
    }
    out->viewport_w = (float)width;
    out->viewport_h = (float)height;
    out->max_depth = 1.0f;
    /* A viewport that is not finite would hand NaN to the device, so the pass covers the whole target instead. */
    if (pass->viewport.enabled && viewport_finite(&pass->viewport)) {
        out->viewport_x = pass->viewport.x;
        out->viewport_y = pass->viewport.y;
        out->viewport_w = pass->viewport.width;
        out->viewport_h = pass->viewport.height;
        out->min_depth = pass->viewport.min_depth;
        out->max_depth = pass->viewport.max_depth;
    }
    out->scissor_w = width;
    out->scissor_h = height;
    if (pass->scissor.enabled) {
        const int64_t x0 = clamp_edge(pass->scissor.x, width);
        const int64_t y0 = clamp_edge(pass->scissor.y, height);
        const int64_t x1 = clamp_edge((int64_t)pass->scissor.x + (int64_t)pass->scissor.width, width);
        const int64_t y1 = clamp_edge((int64_t)pass->scissor.y + (int64_t)pass->scissor.height, height);
        const bool empty = x1 <= x0 || y1 <= y0;
        out->scissor_x = empty ? 0 : (int32_t)x0;
        out->scissor_y = empty ? 0 : (int32_t)y0;
        out->scissor_w = empty ? 0u : (uint32_t)(x1 - x0);
        out->scissor_h = empty ? 0u : (uint32_t)(y1 - y0);
    }
}
