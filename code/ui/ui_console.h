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
 * motech_console_*. This view only draws what that console holds: the drawer skin, the log at its scrollback, a scroll bar and
 * the input line with its caret, through draw_9slice, draw_quad and the PNG font atlas. No other code draws a console.
 */

/**
 * Tells the console how much of its log the drawer shows.
 * @behavior Hands motech_console_set_view the lines on screen, by which a page scrolls, and the oldest lines that fill the
 *           drawer, where scrolling up stops. Call it before UI_ConsoleEmit with the same sizes.
 * @invariant Changes nothing while the console is closed. Returns the errors of UI_ConsoleEmit.
 */
int UI_ConsoleFit(const UI_Assets *assets, MoTechConsole *console, float target_w, float target_h, float design_h);

/**
 * Draws the console drawer.
 * @behavior Draws nothing while the console is closed. While open it draws the drawer over the top of the target, the log
 *           above the prompt and the prompt with a caret at the cursor. A line wider than the drawer goes on in the next
 *           row, a bar the font has no picture for is a slash, and a submitted command has the color of the prompt. A log longer than the drawer has a scroll bar, and
 *           one that is scrolled back says at the end of the prompt row how many lines are newer.
 * @invariant Returns MOTECH_ERR_INVALID for a missing argument and the error of the first failed draw otherwise.
 *            Nothing is substituted for a missing skin or glyph.
 */
int UI_ConsoleEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console,
                   float target_w, float target_h, float design_h);

#endif
