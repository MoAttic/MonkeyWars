/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_MOUSE_H
#define IN_MOUSE_H

#include <stdbool.h>

#include "in_look.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The mouse settings of the Control Options design, section 6. The raw counts of a frame become look units by two plain
   factors and the invert sign. The look is linear: there is no acceleration, no smoothing, no dead zone, no clamp and no
   decay. Every value is the integer of the settings store. */
typedef struct {
    int vertical_ratio; /* 25..200 percent of horizontal */
} IN_MouseTune;

/* Convert a stored mouse sensitivity (tenths: 1..320 for 0.1..32.0) to look units per count. */
double IN_MouseSensitivityScale(int sensitivity);

/* One frame. dx and dy are the raw counts since the last frame, fractions included. Both scale by the sensitivity and the
   vertical one by the ratio. The vertical sign flips when invert is set. The angle of a unit is IN_LookMouseAngles. */
NativeMouseLook IN_MouseUnits(const IN_MouseTune *tune, int sensitivity, bool invert, double dx, double dy);

#ifdef __cplusplus
}
#endif
#endif
