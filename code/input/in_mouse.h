/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_MOUSE_H
#define IN_MOUSE_H

#include <stdbool.h>

#include "in_look.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The mouse settings of the Control Options design, section 6. The raw counts of a frame become look units by two plain
   factors and the invert sign. The look is linear by default: acceleration and smoothing are off until a player turns them
   on, and there is no dead zone, no clamp and no decay. Every value is the integer of the settings store. */
typedef struct {
    int vertical_ratio; /* 25..200 percent of horizontal */
    int acceleration;   /* 0 off, 1 on. Off is a gain of exactly 1 */
    int accel_strength; /* 0..100 percent the gain has grown by at 2000 counts a second */
    int smoothing;      /* 0..100 percent, 0 off, 100 a window of 30 ms */
} IN_MouseTune;

/* What the smoothing still holds back, and the highest gain of the acceleration since the counts were last taken. All zero is
   the reset state. */
typedef struct {
    double x, y;
    double gain;
} IN_MouseFilter;

/* Convert a stored mouse sensitivity (tenths: 1..320 for 0.1..32.0) to look units per count. */
double IN_MouseSensitivityScale(int sensitivity);

/* The gain of the acceleration for a speed in counts a second, a smooth step: 1 at rest and hardly more at the speed of a
   careful aim, 1 plus the strength at 2000 counts a second and 1 plus twice the strength from 4000 on. */
double IN_MouseAccelGain(int strength, double speed);

/* The window of the smoothing in seconds for a percent, 0.030 at 100. */
double IN_MouseSmoothWindow(int percent);

/* Accelerates, then smooths the raw counts since the last take. seconds is the time since that take. With both settings off, or
   with no time passed, the counts come out bit for bit as they went in and the filter holds nothing back. The smoothing delays
   counts and loses none. The speed is that over a tick or longer, so one count is slow at any picture rate, and the gain never
   falls between two takes, so a view that shows each poll of a turn never steps back. Counts that are not finite give no
   motion and reset the filter. */
NativeMouseLook IN_MouseShape(IN_MouseFilter *filter, const IN_MouseTune *tune, double dx, double dy, double seconds);

/* One frame. dx and dy are the counts of IN_MouseShape, fractions included. Both scale by the sensitivity and the
   vertical one by the ratio. The vertical sign flips when invert is set. The angle of a unit is IN_LookMouseAngles. */
NativeMouseLook IN_MouseUnits(const IN_MouseTune *tune, int sensitivity, bool invert, double dx, double dy);

#ifdef __cplusplus
}
#endif
#endif
