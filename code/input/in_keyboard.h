/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keyboard behavior of the Control Options design, section 6: walk mode and speed, and the weapon wheel key
 * (hold, toggle or off, select on release or click). Pure C, no SDL, so the state machines are unit tested on
 * their own. in_input.c feeds them one sample per update and acts on what they return. The tuning struct has
 * the same fields and ranges as NativeKeyboardSettings in the settings store (in_controls.h), which the host
 * copies in through IN_KeyboardSource. */
#ifndef IN_KEYBOARD_H
#define IN_KEYBOARD_H
#ifdef __cplusplus
extern "C" {
#endif

enum { IN_WALK_HOLD, IN_WALK_TOGGLE };
enum { IN_WHEEL_KEY_HOLD, IN_WHEEL_KEY_TOGGLE, IN_WHEEL_KEY_OFF };
enum { IN_WHEEL_PICK_MOUSE, IN_WHEEL_PICK_KEYS };
enum { IN_WHEEL_SELECT_RELEASE, IN_WHEEL_SELECT_CLICK };

typedef struct {
    int walk_mode;           /* 0 hold, 1 toggle */
    int walk_speed;          /* 25..90 percent of run */
    int wheel_key;           /* 0 hold, 1 toggle, 2 off */
    int wheel_pick;          /* 0 mouse, 1 movement keys */
    int wheel_cursor_speed;  /* 1..32, 8 moves the cursor one wheel count per mouse count */
    int wheel_select;        /* 0 release, 1 click */
    int number_keys;         /* 0..1 */
} IN_KeyboardTuning;

/* Factory values: hold, 50, hold, mouse, 8, release, on. */
void IN_KeyboardDefaults(IN_KeyboardTuning *tuning);
/* True when every field is in range. */
int IN_KeyboardValid(const IN_KeyboardTuning *tuning);

/* Walk. down is the walk action's level, run is the full stick value. Returns the stick value for movement:
 * run, or run * walk_speed / 100 while walking. In toggle mode a press (down after up) flips the latch. */
typedef struct { int down, latched; } IN_WalkLatch;
int IN_WalkLevel(IN_WalkLatch *walk, const IN_KeyboardTuning *tuning, int down, int run);

/* Weapon wheel key. One sample per update: key is the wheel key level, click a mouse click that happened since the
 * last sample, cancel an Escape press since the last sample. The result says whether the wheel is open (held, the
 * level the game reads), whether this sample closed it without picking (cancel), and whether the sample used the
 * click (click_used, so the game does not also fire). */
typedef struct { int open, key, blocked; } IN_WheelKey;
typedef struct { int held, cancel, click_used; } IN_WheelStep;
IN_WheelStep IN_WheelKeyStep(IN_WheelKey *wheel, const IN_KeyboardTuning *tuning, int key, int click, int cancel);

/* The wheel cursor: mouse counts are scaled by this gain, cursor_speed / 8. */
float IN_WheelCursorGain(const IN_KeyboardTuning *tuning);

#ifdef __cplusplus
}
#endif
#endif
