/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_present.h"

#include "motech/viewport_cover.h"

#include <math.h>
#include <string.h>

static int64_t clamp_edge(int64_t edge, uint32_t limit) {
    if (edge < 0)
        return 0;
    return edge > (int64_t)limit ? (int64_t)limit : edge;
}

bool R_ViewportCover(const R_Viewport *viewport, R_Scissor *out) {
    if (!viewport || !out || !viewport->enabled)
        return false;
    const MoTechViewportRect view = {viewport->x, viewport->y, viewport->width, viewport->height};
    MoTechViewportPixels pixels;
    if (motech_viewport_cover(view, &pixels) != MOTECH_OK)
        return false;
    *out = (R_Scissor){.x = pixels.px_x,
                       .y = pixels.px_y,
                       .width = (uint32_t)pixels.px_w,
                       .height = (uint32_t)pixels.px_h,
                       .enabled = true};
    return true;
}

/* Divides by a number above zero and rounds toward minus infinity. */
static int64_t floor_divide(int64_t value, int64_t by) {
    return value / by - (value % by < 0 ? 1 : 0);
}

/* Scales a scissor and rounds its edges outward. */
static void scale_scissor(R_Scissor *scissor, R_TargetSize from, R_TargetSize to) {
    const int64_t x0 = floor_divide((int64_t)scissor->x * to.width, from.width);
    const int64_t y0 = floor_divide((int64_t)scissor->y * to.height, from.height);
    const int64_t x1 = -floor_divide(-((int64_t)scissor->x + scissor->width) * to.width, from.width);
    const int64_t y1 = -floor_divide(-((int64_t)scissor->y + scissor->height) * to.height, from.height);
    scissor->x = (int32_t)x0;
    scissor->y = (int32_t)y0;
    scissor->width = (uint32_t)(x1 - x0);
    scissor->height = (uint32_t)(y1 - y0);
}

static bool same_pixels(const R_Scissor *a, const R_Scissor *b) {
    const bool same_place = a->x == b->x && a->y == b->y;
    const bool same_size = a->width == b->width && a->height == b->height;
    return same_place && same_size;
}

void R_ScalePassView(R_Pass *pass, R_TargetSize from, R_TargetSize to) {
    const float sx = (float)to.width / (float)from.width, sy = (float)to.height / (float)from.height;
    R_Scissor cover;
    const bool whole_view = pass->scissor.enabled && R_ViewportCover(&pass->viewport, &cover) &&
                            same_pixels(&cover, &pass->scissor);
    pass->viewport.x *= sx;
    pass->viewport.y *= sy;
    pass->viewport.width *= sx;
    pass->viewport.height *= sy;
    if (whole_view && R_ViewportCover(&pass->viewport, &cover)) {
        pass->scissor = cover;
        return;
    }
    if (pass->scissor.enabled)
        scale_scissor(&pass->scissor, from, to);
}

/* False for NaN and for a number whose integer form, flipped against a target height, could leave
 * int32. */
static bool viewport_number(float value) {
    return fabsf(value) <= 1073741824.0f;
}

static bool viewport_in_range(const R_Viewport *viewport) {
    const bool placed = viewport_number(viewport->x) && viewport_number(viewport->y);
    const bool sized = viewport_number(viewport->width) && viewport_number(viewport->height);
    const bool deep = isfinite(viewport->min_depth) && isfinite(viewport->max_depth);
    return placed && sized && deep;
}

/* Cuts the scissor of a pass to the target. One that lies outside becomes empty. */
static void resolve_scissor(const R_Scissor *scissor, uint32_t width, uint32_t height, R_PassTarget *out) {
    out->scissor_w = width;
    out->scissor_h = height;
    if (!scissor->enabled)
        return;
    const int64_t x0 = clamp_edge(scissor->x, width);
    const int64_t y0 = clamp_edge(scissor->y, height);
    const int64_t x1 = clamp_edge((int64_t)scissor->x + (int64_t)scissor->width, width);
    const int64_t y1 = clamp_edge((int64_t)scissor->y + (int64_t)scissor->height, height);
    const bool empty = x1 <= x0 || y1 <= y0;
    out->scissor_x = empty ? 0 : (int32_t)x0;
    out->scissor_y = empty ? 0 : (int32_t)y0;
    out->scissor_w = empty ? 0u : (uint32_t)(x1 - x0);
    out->scissor_h = empty ? 0u : (uint32_t)(y1 - y0);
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
    /* A viewport that is not finite or past the integer range would hand the device a number it
     * cannot take, so the pass covers the whole target instead. One with no area draws nothing: a
     * device refuses a negative size and would keep the viewport of the pass before, so the pass
     * keeps the whole target and gets an empty scissor. */
    const bool usable = pass->viewport.enabled && viewport_in_range(&pass->viewport);
    const bool no_area = usable && !(pass->viewport.width > 0.0f && pass->viewport.height > 0.0f);
    if (usable && !no_area) {
        out->viewport_x = pass->viewport.x;
        out->viewport_y = pass->viewport.y;
        out->viewport_w = pass->viewport.width;
        out->viewport_h = pass->viewport.height;
        out->min_depth = pass->viewport.min_depth;
        out->max_depth = pass->viewport.max_depth;
    }
    resolve_scissor(&pass->scissor, width, height, out);
    if (no_area) {
        out->scissor_x = 0;
        out->scissor_y = 0;
        out->scissor_w = 0u;
        out->scissor_h = 0u;
    }
}
