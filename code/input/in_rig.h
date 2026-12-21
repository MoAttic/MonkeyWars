/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input test rig: virtual gamepads a headless run plugs in and presses by input frame, and a script that
 * holds keyboard keys by input frame.
 *
 * IN_VIRTUAL_PADS=N attaches N SDL virtual gamepads, so a headless run has one pad per player. IN_VPAD_SCRIPT=FILE
 * presses their buttons: a line is "FRAME PLAYER BUTTON down|up" (BUTTON is an SDL gamepad button name such as a, b,
 * start, dpup), applied when the input frame count reaches FRAME, or "FRAME PLAYER plug [xbox|ps5|switch]" and
 * "FRAME PLAYER unplug" to hot plug the pad of that player. IN_KEY_SCRIPT=FILE holds keys: a line is
 * "FRAME SCANCODE 1|0", an SDL scancode pressed or released when the frame count reaches FRAME.
 */
#ifndef IN_RIG_H
#define IN_RIG_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Attaches the virtual pads and loads the scripts named by the environment. Run once as the plugin is built.
 */
void IN_RigStart(void);

/**
 * Detaches the virtual pads and drops the scripts.
 */
void IN_RigStop(void);

/**
 * Applies the script lines due at the next input frame. Run once per polled frame.
 */
void IN_RigTick(void);

#ifdef __cplusplus
}
#endif

#endif
