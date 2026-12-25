/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_UNPACK_HOLD_H
#define UI_UNPACK_HOLD_H

/**
 * @module The hold after a start that unpacked a ROM: the loading bar stays at 100 percent with a press prompt, a press runs
 *         the whoosh sweep over it, and the boot sequence starts once the sweep has covered it. A start that unpacked nothing
 *         never holds.
 */

/** Game engine ticks each frame of the sweep stands for: 30 frames a second on the 60 tick engine. */
enum { UI_UNPACK_HOLD_TICKS_PER_FRAME = 2 };

/** Plays the cue of the sweep. Answers MOTECH_OK or the status of the refused play. */
typedef int (*UI_UnpackHoldCue)(void);

/**
 * Starts the hold for a start that unpacked a ROM.
 * @param unpacked True when this start unpacked a ROM and has a screen to show the prompt on.
 * @behavior Shows the held loading bar. Does nothing when unpacked is false.
 */
void UI_UnpackHoldArm(bool unpacked);

/**
 * Whether the hold or its sweep still runs, so the boot sequence must wait.
 * @return True from a taken arm until the sweep has covered the screen.
 */
bool UI_UnpackHoldActive(void);

/**
 * Advances the hold one engine tick.
 * @param pressed True when a key or button was pressed since the last tick.
 * @param cue Plays the cue of the sweep as it starts.
 * @return MOTECH_OK, or the first status the cue or a screen change refused with. A refused cue leaves the sweep running.
 * @behavior The first tick drops its press, which was made while the ROM unpacked. Does nothing when no hold is active.
 */
int UI_UnpackHoldTick(bool pressed, UI_UnpackHoldCue cue);

#endif
