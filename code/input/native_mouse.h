/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_MOUSE_H
#define NATIVE_MOUSE_H

#include "native_look.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The mouse processing of the Control Options design, section 6. It sits between the raw relative motion of one
   frame and the sensitivity step. Every value is the integer of the settings store. */
typedef struct {
    int vertical_ratio; /* 25..200 percent of horizontal */
    int acceleration;   /* 0 off, 1 on. Off means a gain of exactly 1 */
    int accel_strength; /* 0..100 */
    int smoothing;      /* 0..100 percent, 0 off, 100 is a 50 ms exponential window */
} NativeMouseTune;

/* The smoothing filter memory. All zero is the reset state. */
typedef struct {
    double x, y;
} NativeMouseState;

/* Convert a stored mouse sensitivity (tenths: 1..320 for 0.1..32.0) to look units per count. */
double native_mouse_sensitivity_scale(int sensitivity);

/* Gain of the acceleration curve for a speed in counts per second.
   gain = 1 + strength / 100 * min(speed / 2000, 2). At rest 1, at most 1 + 2 * strength / 100. */
double native_mouse_accel_gain(int strength, double speed);

/* Window of the smoothing in seconds for a percent: percent / 100 * 0.050. */
double native_mouse_smooth_window(int percent);

/* The frame time in seconds from two nanosecond clock readings, zero when there is no previous reading or the clock did
   not advance. A long frame keeps its real length: the smoothing window and the speed already scale with it. */
double native_mouse_frame_seconds(unsigned long long previous_ns, unsigned long long now_ns);

/* Whole counts of a fractional relative motion event for the integer stick path. The fraction a count has not yet
   reached stays in *remainder, so no motion is lost. Sum of results plus the remainder equals the sum of deltas. */
int native_mouse_whole_counts(double *remainder, double delta);

/* One frame. dx and dy are the counts since the last frame, seconds is the frame time. The order is acceleration,
   smoothing, vertical ratio. A zero or negative frame time applies no acceleration and no smoothing. Sensitivity
   and invert belong to the caller. */
NativeMouseLook native_mouse_process(NativeMouseState *state, const NativeMouseTune *tune, double dx, double dy,
                                 double seconds);

#ifdef __cplusplus
}
#endif
#endif
