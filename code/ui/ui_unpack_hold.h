/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_UNPACK_HOLD_H
#define UI_UNPACK_HOLD_H

#include "motech/extract_screen.h"

struct SysBootFont;

/**
 * @module The hold after a start that extracted a ROM: the completed extraction screen stays with its press prompt, a press
 *         dismisses it with the whoosh, and the boot sequence starts once it has left. A start that extracted nothing never
 *         holds.
 */

/**
 * Starts the hold.
 * @param screen A completed screen, borrowed until the hold ends. nullptr holds nothing.
 * @param font The boot font the screen's lines are set in, borrowed as long.
 */
void UI_UnpackHoldArm(MoTechExtractScreen *screen, const struct SysBootFont *font);

/**
 * Whether the screen still holds or leaves, so the boot sequence must wait.
 * @return True from a taken arm until the screen is dismissed.
 */
bool UI_UnpackHoldActive(void);

/**
 * Advances the hold one engine tick.
 * @param pressed True when a key or button was pressed since the last tick.
 * @param seconds Length of the tick, which the dismiss advances by.
 * @return MOTECH_OK, or the status the screen refused the tick with.
 * @behavior The first tick drops its press, which was made while the ROM was extracted. A press sounds the screen's whoosh.
 *           Does nothing when no hold is active.
 */
int UI_UnpackHoldTick(bool pressed, double seconds);

#endif
