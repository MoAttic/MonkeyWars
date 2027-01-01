/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_INSET_H
#define UI_INSET_H

#include "motech/inset_screen.h"
#include "motech/render.h"
#include "sys/sys_extract_paint.h"

/**
 * @module The inset panel of MoTech over the picture of the game: black with the POWERED BY badge, over the menus and under the
 *         console. Its owner lays it out (motech/inset_screen.h) and this draws it, in the built in font, for as long as it is set.
 */

/**
 * Lays out the panel for a picture.
 * @param user What UI_InsetSet was given.
 * @param width The width of the target in pixels.
 * @param height The height of the target in pixels.
 * @param out Receives the panel.
 * @return MOTECH_OK, or why there is none.
 */
typedef int (*UI_InsetFrameFn)(void *user, float width, float height, MoTechInsetFrame *out);

/**
 * Shows the panel in every frame until it is dropped.
 * @param frame Lays it out, nullptr to drop it.
 * @param user Handed to frame, borrowed.
 * @param font The built in font of its lines, borrowed. Without one the panel has no text.
 */
void UI_InsetSet(UI_InsetFrameFn frame, void *user, const SysBootFont *font);

/**
 * Draws the panel, or nothing while none is set.
 * @param renderer The renderer.
 * @param target_w The target width, checked by the caller.
 * @param target_h The target height, checked by the caller.
 * @return MOTECH_OK or the status the panel or the renderer refused with.
 */
int UI_InsetEmit(const MoTechRendererApi *renderer, float target_w, float target_h);

/**
 * Draws the rectangles of a picture of MoTech.
 * @param renderer The renderer.
 * @param paint The rectangles, from back to front.
 * @param images The image of each skin, nullptr for a flat one.
 * @return MOTECH_OK or the status the renderer refused with.
 */
int UI_PaintEmit(const MoTechRendererApi *renderer, const SysExtractPaint *paint, const MoTechImage *const images[SYS_EXTRACT_SKINS]);

#endif
