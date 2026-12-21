/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keyboard behavior of the Control Options design, section 6: walk mode and speed, and the weapon wheel key
 * (hold, toggle or off, select on release or click). Pure C, no SDL, so the state machines are unit tested on
 * their own. native_input.c feeds them one sample per update and acts on what they return. The tuning struct has
 * the same fields and ranges as NativeKeyboardSettings in the settings store (native_controls.h), which the host
 * copies in through native_input_keyboard_source. */
#ifndef NATIVE_KEYBOARD_H
#define NATIVE_KEYBOARD_H
#ifdef __cplusplus
extern "C" {
#endif

enum { NATIVE_WALK_HOLD, NATIVE_WALK_TOGGLE };
enum { NATIVE_WHEEL_KEY_HOLD, NATIVE_WHEEL_KEY_TOGGLE, NATIVE_WHEEL_KEY_OFF };
enum { NATIVE_WHEEL_PICK_MOUSE, NATIVE_WHEEL_PICK_KEYS };
enum { NATIVE_WHEEL_SELECT_RELEASE, NATIVE_WHEEL_SELECT_CLICK };

typedef struct {
    int walk_mode;           /* 0 hold, 1 toggle */
    int walk_speed;          /* 25..90 percent of run */
    int wheel_key;           /* 0 hold, 1 toggle, 2 off */
    int wheel_pick;          /* 0 mouse, 1 movement keys */
    int wheel_cursor_speed;  /* 1..32, 8 moves the cursor one wheel count per mouse count */
    int wheel_select;        /* 0 release, 1 click */
    int number_keys;         /* 0..1 */
} NativeKeyboardTuning;

/* Factory values: hold, 50, hold, mouse, 8, release, on. */
void native_keyboard_defaults(NativeKeyboardTuning *tuning);
/* True when every field is in range. */
int native_keyboard_valid(const NativeKeyboardTuning *tuning);

/* Walk. down is the walk action's level, run is the full stick value. Returns the stick value for movement:
 * run, or run * walk_speed / 100 while walking. In toggle mode a press (down after up) flips the latch. */
typedef struct { int down, latched; } NativeWalkLatch;
int native_walk_level(NativeWalkLatch *walk, const NativeKeyboardTuning *tuning, int down, int run);

/* Weapon wheel key. One sample per update: key is the wheel key level, click a mouse click that happened since the
 * last sample, cancel an Escape press since the last sample. The result says whether the wheel is open (held, the
 * level the game reads), whether this sample closed it without picking (cancel), and whether the sample used the
 * click (click_used, so the game does not also fire). */
typedef struct { int open, key, blocked; } NativeWheelKey;
typedef struct { int held, cancel, click_used; } NativeWheelStep;
NativeWheelStep native_wheel_key_step(NativeWheelKey *wheel, const NativeKeyboardTuning *tuning, int key, int click, int cancel);

/* The wheel cursor: mouse counts are scaled by this gain, cursor_speed / 8. */
float native_wheel_cursor_gain(const NativeKeyboardTuning *tuning);

#ifdef __cplusplus
}
#endif
#endif
