/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_UNPACK_HOLD_H
#define UI_UNPACK_HOLD_H

#include "motech/extract_screen.h"

struct SysBootFont;

/**
 * @module The hold after a start that extracted a ROM: the completed extraction screen stays with its press prompt. A press
 *         removes it at once and sounds the whoosh, which plays on over the boot sequence. A start that extracted nothing
 *         never holds.
 */

/**
 * Starts the hold.
 * @param screen A completed screen, borrowed until the hold ends. nullptr holds nothing.
 * @param font The boot font the screen's lines are set in, borrowed as long.
 */
void UI_UnpackHoldArm(MoTechExtractScreen *screen, const struct SysBootFont *font);

/**
 * Whether the screen still holds, so the boot sequence must wait.
 * @return True from a taken arm until the screen is dismissed.
 */
bool UI_UnpackHoldActive(void);

/**
 * Advances the hold one engine tick.
 * @param pressed True when a key or button was pressed since the last tick.
 * @behavior The first tick drops its press, which was made while the ROM was extracted. A later press sounds the screen's
 *           whoosh and ends the hold in the same tick. Does nothing when no hold is active.
 */
void UI_UnpackHoldTick(bool pressed);

#endif
