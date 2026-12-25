/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Every range an input setting may take, and every count of choices, named once.
 *
 * The tuning cvars (in_tune.c) and the menu rows take their limits from here, so a range changes in one place and
 * every reader follows it.
 */
#ifndef IN_RANGES_H
#define IN_RANGES_H

/* Raw SDL axis units. The factory stick dead zone and the value past which a pad axis counts as a pressed button. */
enum { IN_DEADZONE_FACTORY_RAW = 8000, IN_BUTTON_THRESHOLD_FACTORY_RAW = 16000 };

/* The control schemes a player plays, by number: 0 NORMAL, 1 ARCADE, 2 PC. */
enum { IN_SCHEMES = 3 };

enum {
    IN_RANGE_SWITCH_MAX = 1,       /* an on and off setting is 0 or 1 */
    IN_RANGE_SENSITIVITY_MIN = 1,  /* look, move and wheel cursor sensitivity */
    IN_RANGE_SENSITIVITY_MAX = 32,
    IN_RANGE_MOUSE_SENSITIVITY_SCALE = 10, /* mouse sensitivity stored in tenths (0.1 to 32.0) */
    IN_RANGE_MOUSE_SENSITIVITY_MIN = 1,
    IN_RANGE_MOUSE_SENSITIVITY_MAX = 320,
    IN_MOUSE_SENSITIVITY_DEFAULT = 80,     /* 8.0 */
    IN_MOUSE_ACCEL_STRENGTH_DEFAULT = 30,  /* percent, in force once acceleration is switched on */
    IN_RANGE_RATIO_MIN = 25,       /* vertical to horizontal look, percent */
    IN_RANGE_RATIO_MAX = 200,
    IN_RANGE_PERCENT_MAX = 100,    /* every percent that starts at 0 */
    IN_BRIGHTNESS_DEFAULT = 50,    /* neutral 1.0x picture on the 0 to 100 brightness bar */
    IN_RANGE_DEAD_ZONE_MAX = 50,   /* move and look dead zone, percent */
    IN_RANGE_OUTER_DEAD_ZONE_MAX = 20,
    IN_RANGE_WALK_SPEED_MIN = 25,  /* percent of run */
    IN_RANGE_WALK_SPEED_MAX = 90,
    IN_RANGE_TRIGGER_MIN = 5,      /* trigger threshold, percent */
    IN_RANGE_TRIGGER_MAX = 95,
    IN_RANGE_RENDER_SCALE_MAX = 200, /* render scale, percent: the Enhanced edition's top */
    IN_CONTROL_SCHEME_MAX = 2,     /* the control schemes are 0 to this */
    IN_WHEEL_KEY_MAX = 2,          /* hold, toggle, off */
    IN_LOOK_CURVE_MAX = 2          /* linear, precise, dynamic */
};

#endif
