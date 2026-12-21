/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input test rig of the debug flavour (native_debug.h): virtual gamepads a headless run plugs in and presses by input frame,
 * and a script that holds keyboard keys by guest controller poll. A build with RAGE_DEBUG_SWITCHES off links the empty
 * stand-ins (native_input_rig_off.c), so the input code is the same with or without a rig. */
#ifndef NATIVE_INPUT_RIG_H
#define NATIVE_INPUT_RIG_H
#include <stdbool.h>
#ifdef NATIVE_INPUT_SDL3
#include <SDL3/SDL_gamepad.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* The most lines a key script holds, so the most keys one call can press. */
enum { NATIVE_RIG_KEYS_MAX = 64 };
/* Once as live input starts: NATIVE_VIRTUAL_PADS=N attaches N SDL virtual gamepads, so a headless run (Xvfb) has one pad per
 * port, and NATIVE_VPAD_SCRIPT=FILE presses their buttons. A line is "FRAME PORT BUTTON down|up" (BUTTON is an SDL gamepad
 * button name: a, b, start, dpup ...), applied when the input frame count reaches FRAME, or "FRAME PORT plug [xbox|ps5|switch]"
 * and "FRAME PORT unplug" to hot-plug that port's pad (the make a plug names gives the pad that make's name and USB ids). */
void native_input_rig_start(void);
/* Once as live input stops: the virtual pads go. */
void native_input_rig_stop(void);
/* Once per input update: the script lines due at this input frame are applied. */
void native_input_rig_tick(void);
/* NATIVE_KEY_SCRIPT=FILE, lines "POLL SCANCODE 1|0": the script holds or releases a keyboard key from guest controller poll POLL
 * on, so a movie run can hold a key the pad movie cannot carry. Answers -1 when no script is loaded. Else it sets held[code]
 * for each of the count keys the script holds now, stores in pressed (at most cap) the codes it pressed since the last call
 * and answers how many. has_focus is only logged. */
int native_input_rig_keys(long poll, int has_focus, bool *held, int count, int *pressed, int cap);
#ifdef NATIVE_INPUT_SDL3
/* The input log, NATIVE_INPUT_LOG=1: one stderr line where the input code changes the ports present, opens a pad, drains its
 * queue, sees a pad button, steps the weapon wheel or moves the keyboard and mouse to a port. A change-only line prints once
 * per change. The input code calls them and decides nothing from the log. */
void native_input_rig_log_ports(const int *present, SDL_Gamepad *const *pads, int count);
void native_input_rig_log_pad_open(SDL_Gamepad *pad, const char *id, int port, int nintendo_confirm, unsigned aliased_triggers);
void native_input_rig_log_drain(int context, int focused);
void native_input_rig_log_pad_button(unsigned which, int button, int context);
void native_input_rig_log_wheel(int port, int key, int held, int mode);
void native_input_rig_log_keyboard(int port, int context, int focus, int scheme);
#endif
#ifdef __cplusplus
}
#endif
#endif
