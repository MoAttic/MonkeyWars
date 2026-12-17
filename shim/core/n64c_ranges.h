/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every range a setting may take, and every count of choices, named once. The tuning cvars (n64c_binds.c), the controls
 * store (native_controls.c), the settings file (native_settings.c), the entry's request check (game_entry.c) and
 * the cvar validators (native_settings_cvars.h) all take their limits from here, and the menu rows take theirs from
 * the controls store (N64cControls_Range), so a range changes in one place and every reader follows it. */
#ifndef N64C_RANGES_H
#define N64C_RANGES_H

enum {
    N64C_RANGE_SWITCH_MAX = 1,       /* an on and off setting is 0 or 1 */
    N64C_RANGE_SENSITIVITY_MIN = 1,  /* look, move and wheel cursor sensitivity */
    N64C_RANGE_SENSITIVITY_MAX = 32,
    N64C_RANGE_MOUSE_SENSITIVITY_SCALE = 10, /* mouse sensitivity stored in tenths (0.1 to 32.0) */
    N64C_RANGE_MOUSE_SENSITIVITY_MIN = 1,
    N64C_RANGE_MOUSE_SENSITIVITY_MAX = 320,
    N64C_MOUSE_SENSITIVITY_DEFAULT = 80,     /* 8.0 */
    N64C_RANGE_RATIO_MIN = 25,       /* vertical to horizontal look, percent */
    N64C_RANGE_RATIO_MAX = 200,
    N64C_RANGE_PERCENT_MAX = 100,    /* every percent that starts at 0 */
    N64C_BRIGHTNESS_DEFAULT = 50,    /* neutral 1.0x picture on the 0 to 100 brightness bar */
    N64C_RANGE_DEAD_ZONE_MAX = 50,   /* move and look dead zone, percent */
    N64C_RANGE_OUTER_DEAD_ZONE_MAX = 20,
    N64C_RANGE_WALK_SPEED_MIN = 25,  /* percent of run */
    N64C_RANGE_WALK_SPEED_MAX = 90,
    N64C_RANGE_TRIGGER_MIN = 5,      /* trigger threshold, percent */
    N64C_RANGE_TRIGGER_MAX = 95,
    N64C_RANGE_RENDER_SCALE_MAX = 200, /* render scale, percent: the Enhanced edition's top */
    N64C_CONTROL_SCHEME_MAX = 2,     /* the control schemes are 0 to this */
    N64C_FRONTEND_LANGUAGE_MAX = 2,  /* the frontend languages are 0 to this */
    N64C_WHEEL_KEY_MAX = 2,          /* hold, toggle, off */
    N64C_LOOK_CURVE_MAX = 2          /* linear, precise, dynamic */
};

#endif
