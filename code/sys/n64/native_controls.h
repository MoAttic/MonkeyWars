/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controls settings store (Control Options design, section 9). Plain C data, every field an int, so a menu
 * page or the input shim can copy it, edit it and hand it back. The store lives in settings.json under "controls"
 * and "bindings". Nothing here is a cvar. Players are 1 to 4 as in the file. 0 is NONE and N64C_CTL_UNSET is "no
 * stored choice". Binding fields are the opaque archive text of the binding encoding and are not parsed here. */
#ifndef RAGE_NATIVE_CONTROLS_H
#define RAGE_NATIVE_CONTROLS_H
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_CTL_PADS_MAX = 16,   /* stored pads, the oldest unseen is dropped for a 17th */
    N64C_CTL_ID_MAX = 96,     /* "pad:<SDL GUID>:<n>" with its NUL */
    N64C_CTL_BIND_MAX = 128,  /* one binding field with its NUL, empty means none */
    N64C_CTL_UNSET = -1       /* player value: no stored assignment */
};

typedef struct {
    int sensitivity;     /* 1..320 in tenths (0.1..32.0), default 80 (8.0) */
    int vertical_ratio;  /* 25..200 percent */
    int invert_y;        /* 0..1 */
    int raw_input;       /* 0..1 */
    int acceleration;    /* 0..1 */
    int accel_strength;  /* 0..100 */
    int smoothing;       /* 0..100 */
} N64cMouseSettings;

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
} N64cGamepadSettings;

typedef struct {
    char id[N64C_CTL_ID_MAX];           /* "pad:<guid>:<n>", never empty in a used entry */
    int player;                         /* N64C_CTL_UNSET, 0 none, 1..4 */
    N64cGamepadSettings settings;       /* the effective values, gamepad_default plus this pad's changes */
    char bindings[N64C_CTL_BIND_MAX];   /* this pad's binding field, empty when it has none */
    int seen;                           /* order of last use, larger is newer */
} N64cStoredPad;

typedef struct {
    int auto_assign;                    /* 0..1, 1 derives the assignment from the connected devices */
    int kbm_player;                     /* keyboard and mouse: N64C_CTL_UNSET, 0 none, 1..4 */
    N64cMouseSettings mouse;
    NativeKeyboardSettings keyboard;
    N64cGamepadSettings gamepad_default;
    char kbm_keyboard[N64C_CTL_BIND_MAX];  /* bindings.kbm.keyboard */
    char kbm_mouse[N64C_CTL_BIND_MAX];     /* bindings.kbm.mouse */
    char pad_template[N64C_CTL_BIND_MAX];  /* bindings.pad_template, what a pad with no field of its own starts from */
    int pad_count;                         /* used entries of pads[], 0..N64C_CTL_PADS_MAX */
    int seen_next;                         /* the seen value the next touched pad takes */
    N64cStoredPad pads[N64C_CTL_PADS_MAX];
} N64cControlSettings;

/* Factory values of section 6. */
void N64cControls_Defaults(N64cControlSettings *settings);
/* True when every value is in range. On false, why (if not NULL) names the first bad field. */
bool N64cControls_Check(const N64cControlSettings *settings, char *why, size_t capacity);
/* The limits of one stored value: the group it is in and its offset in that group's struct (offsetof). The store checks
 * itself by the same table, and the menu rows and the settings file read their limits from it. False for an offset that
 * names no value. */
typedef enum { N64C_CONTROL_MOUSE, N64C_CONTROL_KEYBOARD, N64C_CONTROL_GAMEPAD } N64cControlGroup;
bool N64cControls_Range(N64cControlGroup group, size_t offset, int *minimum, int *maximum);
/* The stored entry for a pad id, or NULL. */
N64cStoredPad *N64cControls_FindPad(N64cControlSettings *settings, const char *id);
/* Find or add the entry for a pad id and mark it the newest. A new entry starts from gamepad_default, player unset,
 * bindings empty. When 16 are stored the entry with the smallest seen is dropped first. NULL for a bad id. */
N64cStoredPad *N64cControls_TouchPad(N64cControlSettings *settings, const char *id);

/* The live store, one copy for the process. Both are safe from any thread. Get copies it out. Set checks the copy,
 * and on a bad value changes nothing and returns false with why filled. A Set is written with the next settings
 * save. Com_ConfigLoad replaces the store from settings.json. */
void NativeControls_Get(N64cControlSettings *out);
bool NativeControls_Set(const N64cControlSettings *settings, char *why, size_t capacity);

/* The store as console command lines, the form config.cfg keeps it in so that exec restores it (Quake III keeps bindings
 * the same way). ctl sets one value (ctl mouse sensitivity 80, ctl assign kbm 1, ctl bindings keyboard <text>), padcfg sets
 * one stored pad (padcfg "<id>" <player> then its sixteen settings) and padbind its binding text. Pads come oldest
 * first. Returns the length written, 0 when it does not fit. */
size_t NativeControls_FormatCommands(const N64cControlSettings *settings, char *out, size_t capacity);
/* Applies one such command (argv[0] is ctl, padcfg or padbind) to a store. False, with why filled, for a command or a
 * value that does not fit, and the store must then be dropped: it may hold the half applied command. */
bool NativeControls_ApplyCommand(N64cControlSettings *settings, int argc, char *const *argv, char *why, size_t capacity);

/* Mailbox between native options pages (guest thread) and binding_menu.c (window thread). */
void In_NativeControlSettingsNow(N64cControlSettings *out);
void In_NativeControlSettingsAsk(const N64cControlSettings *requested);
int In_NativeControlSettingsAnswer(char *error, size_t capacity);
/* Periodic vibrate and LED blink while configuring a player's controls (1..4, or 0 to stop). */
void In_NativeControlPulse(int player);

#ifdef __cplusplus
}
#endif
#endif
