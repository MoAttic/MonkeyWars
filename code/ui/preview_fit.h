/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PREVIEW_FIT_H
#define PREVIEW_FIT_H
/* Where a menu 3D preview lands in its bay.
 *
 * The cartridge drew every preview through the one full screen camera of the menu and cut each to its panel, so the model
 * positions of its tables only stand inside a panel under that camera. The fit keeps that camera: it lays the cartridge's
 * whole 4:3 picture over the target so that the cartridge panel's centre falls on the bay's centre and the panel is as
 * large as the bay allows, with one uniform scale. The picture may leave the target on any side, so it is folded into the
 * projection and the draw uses the whole target as its viewport and the bay as its scissor.
 * Pure C: every size is an argument. */
#include <stdbool.h>
#include <stddef.h>

#include "mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The menu grid the cartridge's panel rectangles are written on, shown at 4:3. */
#define PREVIEW_GRID_COLUMNS 284.0f
#define PREVIEW_GRID_ROWS 222.0f

/* The scale and the offset the fit puts on clip x and y. */
typedef struct {
    float scale_x, scale_y;
    float offset_x, offset_y;
} PreviewFit;

/* Fits a cartridge panel, in grid cells, to a bay, in target pixels. Answers false and writes nothing for a target, a
 * panel or a bay with no area. */
static inline bool preview_fit(float target_w, float target_h, MwuiRect panel, MwuiRect bay, PreviewFit *out)
{
    const float panel_w = panel.x1 - panel.x0, panel_h = panel.y1 - panel.y0;
    const float bay_w = bay.x1 - bay.x0, bay_h = bay.y1 - bay.y0;
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f) || !(panel_w > 0.0f) || !(panel_h > 0.0f) || !(bay_w > 0.0f) ||
        !(bay_h > 0.0f))
        return false;
    /* The height of the whole picture in target pixels: the panel fills the bay along the axis that runs out first. */
    const float by_height = bay_h * PREVIEW_GRID_ROWS / panel_h;
    const float by_width = bay_w * PREVIEW_GRID_COLUMNS / panel_w * 3.0f / 4.0f;
    const float picture_h = by_height < by_width ? by_height : by_width;
    const float picture_w = picture_h * 4.0f / 3.0f;
    const float panel_x = (panel.x0 + panel.x1) * 0.5f / PREVIEW_GRID_COLUMNS;
    const float panel_y = (panel.y0 + panel.y1) * 0.5f / PREVIEW_GRID_ROWS;
    const float centre_x = (bay.x0 + bay.x1) * 0.5f + (0.5f - panel_x) * picture_w;
    const float centre_y = (bay.y0 + bay.y1) * 0.5f + (0.5f - panel_y) * picture_h;
    *out = (PreviewFit){.scale_x = picture_w / target_w,
                        .scale_y = picture_h / target_h,
                        .offset_x = 2.0f * centre_x / target_w - 1.0f,
                        .offset_y = 1.0f - 2.0f * centre_y / target_h};
    return true;
}

/* Folds the fit into a column major projection. Depth and w stay as they are. */
static inline void preview_fit_project(const PreviewFit *fit, const float projection[16], float out[16])
{
    for (size_t column = 0; column < 4; ++column) {
        const float *in = &projection[column * 4];
        out[column * 4 + 0] = fit->scale_x * in[0] + fit->offset_x * in[3];
        out[column * 4 + 1] = fit->scale_y * in[1] + fit->offset_y * in[3];
        out[column * 4 + 2] = in[2];
        out[column * 4 + 3] = in[3];
    }
}

/* Pulls a fitted camera back from a model that does not fit its bay: the picture shrinks by scale, and the line that stands
 * anchor bay heights under the top of the bay stays where it is. A scale of 1 leaves the fit as it is. Answers false and
 * writes nothing for a target or a bay with no area, a scale outside (0, 1] or an anchor outside [0, 1.5]. */
static inline bool preview_fit_pull_back(PreviewFit *fit, float target_w, float target_h, MwuiRect bay, float scale,
                                         float anchor)
{
    if (!fit || !(target_w > 0.0f) || !(target_h > 0.0f) || !(bay.x1 > bay.x0) || !(bay.y1 > bay.y0) || !(scale > 0.0f) ||
        !(scale <= 1.0f) || !(anchor >= 0.0f) || !(anchor <= 1.5f))
        return false;
    const float still_x = (bay.x0 + bay.x1) / target_w - 1.0f;
    const float still_y = 1.0f - 2.0f * (bay.y0 + anchor * (bay.y1 - bay.y0)) / target_h;
    *fit = (PreviewFit){.scale_x = fit->scale_x * scale,
                        .scale_y = fit->scale_y * scale,
                        .offset_x = still_x + scale * (fit->offset_x - still_x),
                        .offset_y = still_y + scale * (fit->offset_y - still_y)};
    return true;
}

#ifdef __cplusplus
}
#endif
#endif
