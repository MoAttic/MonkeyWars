/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_CONSOLE_H
#define UI_CONSOLE_H

#include "motech/console.h"
#include "motech/render.h"
#include "ui_assets.h"

/**
 * @module The drop down console view.
 *
 * The console itself is the MoTech console: commands, cvars, history, the log ring and the line editor live in
 * motech_console_*. This view only draws what that console holds: the drawer skin, the newest log lines and the input line
 * with its caret, through draw_9slice, draw_quad and the PNG font atlas.
 */

/**
 * Draws the console drawer.
 * @behavior Draws nothing while the console is closed. While open it draws the drawer over the top of the target, the
 *           newest log lines above the prompt and the prompt with a caret.
 * @invariant Returns MOTECH_ERR_INVALID for a missing argument and the error of the first failed draw otherwise.
 *            Nothing is substituted for a missing skin or glyph.
 */
int UI_ConsoleEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console,
                   float target_w, float target_h, float design_h);

#endif
