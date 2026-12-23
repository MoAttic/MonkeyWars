/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_MOUSE_H
#define IN_MOUSE_H

#include "in_look.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The mouse processing of the Control Options design, section 6. It sits between the raw relative motion of one
   frame and the sensitivity step. The look is the delta itself, 1 to 1 and linear: there is no acceleration, no
   smoothing, no clamp and no decay. Every value is the integer of the settings store. */
typedef struct {
    int vertical_ratio; /* 25..200 percent of horizontal */
} IN_MouseTune;

/* Convert a stored mouse sensitivity (tenths: 1..320 for 0.1..32.0) to look units per count. */
double IN_MouseSensitivityScale(int sensitivity);

/* Whole counts of a fractional relative motion event for the integer stick path. The fraction a count has not yet
   reached stays in *remainder, so no motion is lost. Sum of results plus the remainder equals the sum of deltas. */
int IN_MouseWholeCounts(double *remainder, double delta);

/* One frame. dx and dy are the counts since the last frame. Horizontal passes unchanged and vertical is scaled by the
   ratio. Sensitivity and invert belong to the caller. */
NativeMouseLook IN_MouseProcess(const IN_MouseTune *tune, double dx, double dy);

#ifdef __cplusplus
}
#endif
#endif
