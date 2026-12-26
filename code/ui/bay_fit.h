/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BAY_FIT_H
#define UI_BAY_FIT_H
/* The words the menus and the shared viewport of MoTech use for a 3D bay.
 *
 * The cartridge drew every preview through the one full screen camera of the menu and cut each to its panel, so the model
 * positions of its tables only stand inside a panel under that camera. motech_viewport_embed_fit keeps that camera and lays the
 * panel over a bay. This turns the panels and the boxes of the menu into what it takes. */
#include <math.h>

#include "motech/status.h"
#include "motech/viewport.h"

#include "mwui_menu.h"
#include "portrait_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The menu grid the panels of the cartridge are written on, whose picture the camera shows at 4:3. */
#define BAY_GRID_COLUMNS 284.0f
#define BAY_GRID_ROWS 222.0f
#define BAY_PICTURE (4.0f / 3.0f)

/* A box of the menu, in target pixels, as a bay. */
static inline MoTechViewportRect bay_of_box(MwuiRect box)
{
    return (MoTechViewportRect){box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0};
}

/* The camera of the menu with a panel of the cartridge, in cells of its grid, as the part of the picture a bay shows. */
static inline MoTechSubViewportCamera bay_camera(MwuiRect panel)
{
    return (MoTechSubViewportCamera){.panel = {panel.x0 / BAY_GRID_COLUMNS, panel.y0 / BAY_GRID_ROWS,
                                               (panel.x1 - panel.x0) / BAY_GRID_COLUMNS, (panel.y1 - panel.y0) / BAY_GRID_ROWS},
                                     .aspect = BAY_PICTURE};
}

/* Lays the camera of the menu over a target so that a bay shows a part of its picture. The part may reach past the picture on
 * any side, as a wide bay at the edge of the screen does, so the fit is made for as much of it as the picture holds and drawn
 * back to the whole. Answers as motech_viewport_embed_fit, and MOTECH_ERR_INVALID for a part whose middle is outside the
 * picture. */
static inline int bay_show(MoTechViewportSize target, MoTechViewportRect bay, const PortraitFrame *frame, MoTechSubViewportFit *out)
{
    if (!frame || !(bay.h > 0.0f) || !(frame->height > 0.0f))
        return MOTECH_ERR_INVALID;
    const float width = frame->height * bay.w / bay.h;
    const float across = 2.0f * fminf(frame->x, BAY_PICTURE - frame->x) / width;
    const float down = 2.0f * fminf(frame->y, 1.0f - frame->y) / frame->height;
    const float held = 0.99f * fminf(1.0f, fminf(across, down));
    if (!(held > 0.0f))
        return MOTECH_ERR_INVALID;
    const MoTechSubViewportCamera camera = {
        .panel = {(frame->x - 0.5f * held * width) / BAY_PICTURE, frame->y - 0.5f * held * frame->height,
                  held * width / BAY_PICTURE, held * frame->height},
        .aspect = BAY_PICTURE};
    MoTechSubViewportFit fit;
    int status = motech_viewport_embed_fit(target, bay, &camera, &fit);
    if (status == MOTECH_OK)
        status = motech_viewport_embed_pull_back(target, bay, held, 0.5f, &fit);
    if (status == MOTECH_OK)
        *out = fit;
    return status;
}

#ifdef __cplusplus
}
#endif
#endif
