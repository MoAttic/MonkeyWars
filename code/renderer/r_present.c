/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_present.h"
#include <string.h>

static int64_t clamp_edge(int64_t edge, uint32_t limit) {
    if (edge < 0)
        return 0;
    return edge > (int64_t)limit ? (int64_t)limit : edge;
}

void R_ResolvePassTarget(const R_Pass *pass, size_t index, uint32_t width, uint32_t height, R_PassTarget *out) {
    memset(out, 0, sizeof(*out));
    /* The first pass owns the whole target: a frame that skips the clear presents what the last frame, or nothing at
     * all, left behind outside the region its passes drew. */
    const bool first = index == 0;
    out->clear_color = first || (pass->clear_flags & R_CLEAR_COLOR) != 0;
    out->clear_depth = first || (pass->clear_flags & R_CLEAR_DEPTH) != 0;
    if ((pass->clear_flags & R_CLEAR_COLOR) != 0) {
        memcpy(out->color, pass->clear_color, sizeof(out->color));
    } else {
        out->color[3] = 1.0f;
    }
    out->viewport_w = (float)width;
    out->viewport_h = (float)height;
    out->max_depth = 1.0f;
    if (pass->viewport.enabled) {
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
