/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_MESSAGE_H
#define UI_MESSAGE_H

/**
 * @module A short message in the top right corner over the game and the menus: a line of gold and a line of white on a dark plate. It
 * takes no input, stops nothing and goes by itself. One shows at a time.
 */

#include <stdbool.h>

#include "motech/render.h"
#include "ui_assets.h"

/**
 * Shows a message in place of the last one.
 * @param title The line of gold, which may be empty.
 * @param text The line of white, which may be empty. A message with neither line shows nothing.
 */
void UI_MessageShow(const char *title, const char *text);

/**
 * Tells whether a message shows.
 * @return True from a show until its time is over.
 */
bool UI_MessageBusy(void);

/**
 * Lets the time of the message pass.
 * @param seconds The length of a tick.
 */
void UI_MessageStep(double seconds);

/**
 * Draws the message.
 * @param assets The assets with the menu font.
 * @param renderer The renderer.
 * @param target_w The target width.
 * @param target_h The target height.
 * @return MOTECH_OK, also with no message, or the error of the first failed draw.
 * @behavior A line wider than the plate loses its end, and a character that the font lacks is a question mark.
 */
int UI_MessageEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h);

#endif
