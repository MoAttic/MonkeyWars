/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controls settings store (Control Options design, section 9). Plain C data, every field an int, so a menu
 * page or the input shim can copy it, edit it and hand it back. The store lives in config.cfg as ctl,
 * padcfg and padbind lines. Nothing here is a cvar. Players are 1 to 4 as in the file. 0 is NONE and IN_CTL_UNSET is "no
 * stored choice". Binding fields are the opaque archive text of the binding encoding and are not parsed here. */
#ifndef RAGE_NATIVE_CONTROLS_H
#define RAGE_NATIVE_CONTROLS_H
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    IN_CTL_PADS_MAX = 16,   /* stored pads, the oldest unseen is dropped for a 17th */
    IN_CTL_ID_MAX = 96,     /* "pad:<SDL GUID>:<n>" with its NUL */
    IN_CTL_BIND_MAX = 128,  /* one binding field with its NUL, empty means none */
    IN_CTL_UNSET = -1       /* player value: no stored assignment */
};

typedef struct {
    int sensitivity;     /* 1..320 in tenths (0.1..32.0), default 80 (8.0) */
    int vertical_ratio;  /* 25..200 percent */
    int invert_y;        /* 0..1 */
    int raw_input;       /* 0..1 */
    int acceleration;    /* 0..1 */
    int accel_strength;  /* 0..100 */
    int smoothing;       /* 0..100 */
} IN_MouseSettings;

typedef struct {
    int walk_mode;           /* 0 hold, 1 toggle */
    int walk_speed;          /* 25..90 percent of run */
    int wheel_key;           /* 0 hold, 1 toggle, 2 off */
    int wheel_pick;          /* 0 mouse, 1 movement keys */
    int wheel_cursor_speed;  /* 1..32 */
    int wheel_select;        /* 0 release, 1 click */
    int number_keys;         /* 0..1 */
} NativeKeyboardSettings;

typedef struct {
    int look_sensitivity;       /* 1..32 */
    int look_vertical_ratio;    /* 25..200 percent */
    int invert_y;               /* 0..1 */
    int look_invert_x;          /* 0..1 */
    int look_curve;             /* 0 linear, 1 precise, 2 dynamic */
    int move_dead_zone;         /* 0..50 percent */
    int move_sensitivity;       /* 1..32 */
    int move_invert_x;          /* 0..1 */
    int move_invert_y;          /* 0..1 */
    int look_dead_zone;         /* 0..50 percent */
    int outer_dead_zone;        /* 0..20 percent */
    int dead_zone_shape;        /* 0 radial, 1 axial */
    int trigger_threshold;      /* 5..95 percent */
    int stick_layout;           /* 0 default, 1 southpaw */
    int vibration;              /* 0..1 */
    int vibration_strength;     /* 0..100 percent */
} IN_GamepadSettings;

typedef struct {
    char id[IN_CTL_ID_MAX];           /* "pad:<guid>:<n>", never empty in a used entry */
    int player;                         /* IN_CTL_UNSET, 0 none, 1..4 */
    IN_GamepadSettings settings;       /* the effective values, gamepad_default plus this pad's changes */
    char bindings[IN_CTL_BIND_MAX];   /* this pad's binding field, empty when it has none */
    int seen;                           /* order of last use, larger is newer */
} IN_StoredPad;

typedef struct {
    int auto_assign;                    /* 0..1, 1 derives the assignment from the connected devices */
    int kbm_player;                     /* keyboard and mouse: IN_CTL_UNSET, 0 none, 1..4 */
    IN_MouseSettings mouse;
    NativeKeyboardSettings keyboard;
    IN_GamepadSettings gamepad_default;
    char kbm_keyboard[IN_CTL_BIND_MAX];  /* bindings.kbm.keyboard */
    char kbm_mouse[IN_CTL_BIND_MAX];     /* bindings.kbm.mouse */
    char pad_template[IN_CTL_BIND_MAX];  /* bindings.pad_template, what a pad with no field of its own starts from */
    int pad_count;                         /* used entries of pads[], 0..IN_CTL_PADS_MAX */
    int seen_next;                         /* the seen value the next touched pad takes */
    IN_StoredPad pads[IN_CTL_PADS_MAX];
} IN_ControlSettings;

/* Factory values of section 6. */
void IN_ControlsDefaults(IN_ControlSettings *settings);
/* True when every value is in range. On false, why (if not NULL) names the first bad field. */
bool IN_ControlsCheck(const IN_ControlSettings *settings, char *why, size_t capacity);
/* The limits of one stored value: the group it is in and its offset in that group's struct (offsetof). The store checks
 * itself by the same table, and the menu rows and the settings file read their limits from it. False for an offset that
 * names no value. */
typedef enum { IN_CONTROL_MOUSE, IN_CONTROL_KEYBOARD, IN_CONTROL_GAMEPAD } IN_ControlGroup;
bool IN_ControlsRange(IN_ControlGroup group, size_t offset, int *minimum, int *maximum);
/* The stored entry for a pad id, or NULL. */
IN_StoredPad *IN_ControlsFindPad(IN_ControlSettings *settings, const char *id);
/* Find or add the entry for a pad id and mark it the newest. A new entry starts from gamepad_default, player unset,
 * bindings empty. When 16 are stored the entry with the smallest seen is dropped first. NULL for a bad id. */
IN_StoredPad *IN_ControlsTouchPad(IN_ControlSettings *settings, const char *id);

/* The live store, one copy for the process. Both are safe from any thread. Get copies it out. Set checks the copy,
 * and on a bad value changes nothing and returns false with why filled. A Set is written with the next settings
 * save. exec config.cfg replaces the store. */
void IN_ControlsGet(IN_ControlSettings *out);
bool IN_ControlsSet(const IN_ControlSettings *settings, char *why, size_t capacity);

/* The store as console command lines, the form config.cfg keeps it in so that exec restores it (Quake III keeps bindings
 * the same way). ctl sets one value (ctl mouse sensitivity 80, ctl assign kbm 1, ctl bindings keyboard <text>), padcfg sets
 * one stored pad (padcfg "<id>" <player> then its sixteen settings) and padbind its binding text. Pads come oldest
 * first. Returns the length written, 0 when it does not fit. */
size_t IN_ControlsFormatCommands(const IN_ControlSettings *settings, char *out, size_t capacity);
/* Applies one such command (argv[0] is ctl, padcfg or padbind) to a store. False, with why filled, for a command or a
 * value that does not fit, and the store must then be dropped: it may hold the half applied command. */
bool IN_ControlsApplyCommand(IN_ControlSettings *settings, int argc, char *const *argv, char *why, size_t capacity);

/* Mailbox between native options pages (guest thread) and binding_menu.c (window thread). */
void IN_ControlSettingsNow(IN_ControlSettings *out);
void IN_ControlSettingsAsk(const IN_ControlSettings *requested);
int IN_ControlSettingsAnswer(char *error, size_t capacity);
/* Periodic vibrate and LED blink while configuring a player's controls (1..4, or 0 to stop). */
void In_NativeControlPulse(int player);

#ifdef __cplusplus
}
#endif
#endif
