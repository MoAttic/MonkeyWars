/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input test rig: virtual gamepads a headless run plugs in and presses by input frame, and a script that
 * holds keyboard keys by input frame.
 *
 * IN_VIRTUAL_PADS=N attaches N SDL virtual gamepads, so a headless run has one pad per player. IN_VPAD_SCRIPT=FILE
 * presses their buttons: a line is "FRAME PLAYER BUTTON down|up" (BUTTON is an SDL gamepad button name such as a, b,
 * start, dpup), applied when the input frame count reaches FRAME, or "FRAME PLAYER plug [xbox|ps5|switch]" and
 * "FRAME PLAYER unplug" to hot plug the pad of that player. IN_KEY_SCRIPT=FILE holds keys: a line is
 * "FRAME SCANCODE 1|0", an SDL scancode pressed or released when the frame count reaches FRAME. A blank line and a line
 * starting with # say nothing. Every other line that is not one of these is refused and named on the log.
 */
#ifndef IN_RIG_H
#define IN_RIG_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Adds the lines of a pad script and of a key script to the rig.
 * @param pad_path The pad script, or nullptr for none.
 * @param key_path The key script, or nullptr for none.
 * @return MOTECH_OK, MOTECH_ERR_IO for a file that cannot be read, or MOTECH_ERR_INVALID when a line was refused. The
 * lines that were taken stay either way.
 */
int IN_RigLoad(const char *pad_path, const char *key_path);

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
