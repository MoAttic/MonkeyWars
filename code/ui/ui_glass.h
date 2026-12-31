/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A pane of glass, drawn from the look of the theme: a shade that is dark at the top of the pane and clears toward its
 *         foot, and warm light on the upper part of every band. The bands belong to the window, so they stand still while a
 *         pane folds, and a band edge inside a pixel takes its share of that pixel.
 */
#ifndef UI_GLASS_H
#define UI_GLASS_H

#include "menu_transition.h"
#include "motech/render.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Draws a pane. It has no border: its outermost pixels clear over the edge of the look.
 * @param r The renderer.
 * @param look The look.
 * @param box The pane, its edges on whole pixels.
 * @param scale The window pixels of one design unit.
 * @param dip The depth of the static, 0 at rest and 1 at its deepest.
 * @return A MoTechStatus.
 */
int UI_GlassDraw(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale, float dip);

/**
 * Draws the dark bands of a pane once more over its words, so the letters stand in the glass.
 * @param r The renderer.
 * @param look The look.
 * @param box The pane, its edges on whole pixels.
 * @param scale The window pixels of one design unit.
 * @return A MoTechStatus.
 */
int UI_GlassOver(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale);

/**
 * Draws a pane whose four corners are cut at an angle. A line lies along its edge, so it does not clear there, and no words stand in it
 * that its bands would be drawn over again.
 * @param r The renderer.
 * @param look The look.
 * @param box The pane.
 * @param scale The window pixels of one design unit.
 * @param across How far a cut runs along the top and the foot, in pixels.
 * @param down How far it runs along the sides.
 * @return A MoTechStatus.
 */
[[nodiscard]] int UI_GlassCut(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale, float across, float down);

/**
 * Draws the rising band of a pane (menu_transition.h) over its scanlines, clipped to the pane.
 * @param rest The pane at rest.
 * @param now The pane as it is drawn.
 * @param picture_h The height of the picture in pixels.
 * @param rise menu_band_rise of the pane.
 * @return MOTECH_OK or a negative MoTechStatus of a refused draw.
 */
[[nodiscard]] int UI_GlassBand(const MoTechRendererApi *r, MwuiRect rest, MwuiRect now, float picture_h, float rise);

#ifdef __cplusplus
}
#endif

#endif
