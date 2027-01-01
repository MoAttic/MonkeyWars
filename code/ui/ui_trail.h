/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A line that winds as it likes, as the ways of The Netherscape do. The archive holds lines of a few slopes alone, so this one is
 * drawn as round dots close enough to run into each other. Every dot is a quad, so a soft pane, a floating window and a fold cut it as
 * they cut a picture.
 */
#ifndef UI_TRAIL_H
#define UI_TRAIL_H

#include "motech/render.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Draws the strands of a trail in the colour of its node.
 * @param r The renderer.
 * @param dot The picture of a round dot (UI_SHADE_DOT).
 * @param box The solved node, a fill with a trail and with cells.
 * @param alpha The draw alpha.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a node with no trail or no cells or the first refusal of the renderer.
 */
int UI_TrailDraw(const MoTechRendererApi *r, const MoTechImage *dot, const MwuiBox *box, uint8_t alpha);

#ifdef __cplusplus
}
#endif

#endif
