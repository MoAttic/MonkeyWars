/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_UNPACK_HOLD_H
#define UI_UNPACK_HOLD_H

#include "motech/extract_screen.h"

struct SysBootFont;

/**
 * @module The hold after a start that extracted a ROM: the completed extraction screen stays with its press prompt. A press
 *         sounds the whoosh and sweeps the screen to black (MENU_SWEEP_MATCH), and the boot sequence follows the black. A
 *         start that extracted nothing and lacks nothing never holds. A screen that says that the game cannot be played ends
 *         the game at the press.
 */

/**
 * Starts the hold.
 * @param screen A completed screen, borrowed until the hold ends. nullptr holds nothing.
 * @param font The boot font the screen's lines are set in, borrowed as long.
 */
void UI_UnpackHoldArm(MoTechExtractScreen *screen, const struct SysBootFont *font);

/**
 * Whether the screen still holds, so the boot sequence must wait.
 * @return True from a taken arm until the sweep after the press is over.
 */
bool UI_UnpackHoldActive(void);

/**
 * Advances the hold one engine tick.
 * @param pressed True when a key or button was pressed since the last tick.
 * @param seconds Length of the tick, which moves the sweep.
 * @behavior The first tick drops its press, which was made while the ROM was extracted. A later press sounds the screen's
 *           whoosh and starts the sweep over the screen, and the hold ends on the tick that ends the sweep. A press during
 *           the sweep does nothing. A press that exits the game starts no sweep, and the screen stays black until the game has
 *           ended. Does nothing when no hold is active. The cover screens must be registered and the menus
 *           bound to their assets (ui_screen.h), or the press ends the hold at once and says so on stderr.
 * @return True when the press exits the game, which the caller must then end.
 */
bool UI_UnpackHoldTick(bool pressed, double seconds);

#endif
