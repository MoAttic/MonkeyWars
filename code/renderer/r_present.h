/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_PRESENT_H
#define R_PRESENT_H
#include "renderer/r_public.h"
#include <stddef.h>
#include <stdint.h>

/* The target state one pass runs with. Every pass states its own viewport and scissor, so no pass inherits a clip from
 * an earlier one. The first pass of a frame always clears the color and the depth of the whole target: a frame that
 * presents is fully written, whatever region its passes draw (a scissored 3D preview included). */
typedef struct {
    bool clear_color;
    bool clear_depth;
    float color[4];
    float viewport_x, viewport_y, viewport_w, viewport_h;
    float min_depth, max_depth;
    int32_t scissor_x, scissor_y;
    uint32_t scissor_w, scissor_h;
} R_PassTarget;

#ifdef __cplusplus
extern "C" {
#endif
/* Resolves pass `index` of a frame against a target of width by height pixels. The scissor never leaves the target. */
void R_ResolvePassTarget(const R_Pass *pass, size_t index, uint32_t width, uint32_t height, R_PassTarget *out);

/* The whole pixels of a viewport: those whose centre lies in it, which are the ones a fill of it draws. So every pass that
 * draws, fills or clears the same view covers the same pixels, and views that share an edge, in a split screen of any
 * number, leave no pixel out and share none. A view that holds no centre takes the pixel it starts in. The target clamp
 * stays with R_ResolvePassTarget, which also takes a part outside it. False when the viewport is disabled, not finite,
 * empty or past the range of a scissor, and *out is then untouched. */
bool R_ViewportCover(const R_Viewport *viewport, R_Scissor *out);

/* A target size in pixels, each side at least 1. */
typedef struct {
    uint32_t width, height;
} R_TargetSize;

/* Moves the viewport and the scissor of a pass from one target size to another. A scissor that is the cover of its viewport
 * stays the cover, so split screen views still share no pixel. Any other scissor rounds outward. */
void R_ScalePassView(R_Pass *pass, R_TargetSize from, R_TargetSize to);
#ifdef __cplusplus
}
#endif
#endif
