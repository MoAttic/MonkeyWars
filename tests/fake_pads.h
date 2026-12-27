/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Fake gamepads in place of SDL's joystick and gamepad subsystems, for tests that plug pads in
 * through the input rig. No device of the host is read. A plug, a pull, a button and an axis reach
 * the SDL event queue as SDL reports them. Link the target through rage_fake_pads of
 * fake_pads.cmake. */
#ifndef FAKE_PADS_H
#define FAKE_PADS_H

/* Starts the SDL event queue the fake reports into, and ends the run when it does not start. */
void FakePads_Start(void);

#endif
