/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PREVIEW_SPIN_H
#define PREVIEW_SPIN_H
/* The turn and the wobble of a model that spins on its own, the same at every tick rate and every picture rate.
 *
 * A caller picks the unit of time, such as a second or a built frame, and gives its rates in it. Both angles stay wrapped,
 * so a model that turns for days loses no precision. Pure C: nothing reads a clock. */
#include <math.h>
#include <stdbool.h>

#include "motech/interp.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PREVIEW_FULL_TURN 6.283185307179586

/* Radians in one unit of time. */
typedef struct {
    double turn, wobble;
} PreviewSpinRate;

/* Both angles after a tick, in radians from minus pi to pi. A zeroed value is the start. */
typedef struct {
    double turn, wobble;
} PreviewSpinState;

/* What a picture shows: the turn in radians and the height of the wobble wave from -1 to 1. */
typedef struct {
    float turn, wave;
} PreviewSpinPose;

/* Moves a spin on by dt. Many short steps and one long step of the same length end at the same angle. Answers false and
 * leaves the state alone for a null argument, a value that is not finite or a dt below 0. */
static inline bool preview_spin_step(PreviewSpinState *state, const PreviewSpinRate *rate, double dt)
{
    if (!state || !rate || !(dt >= 0.0))
        return false;
    /* The remainder of a value that is not finite is a NaN, so one test covers every input. */
    const double turn = remainder(state->turn + rate->turn * dt, PREVIEW_FULL_TURN);
    const double wobble = remainder(state->wobble + rate->wobble * dt, PREVIEW_FULL_TURN);
    if (isnan(turn) || isnan(wobble))
        return false;
    *state = (PreviewSpinState){.turn = turn, .wobble = wobble};
    return true;
}

/* Samples a spin between its last two ticks: prev at alpha 0, curr at alpha 1. Both angles take the short way, so a tick
 * turns less than half a turn. Answers false and writes nothing for a null argument, an angle that is not finite or an
 * alpha outside 0 to 1. */
static inline bool preview_spin_sample(const PreviewSpinState *prev, const PreviewSpinState *curr, double alpha,
                                       PreviewSpinPose *out)
{
    float turn, wobble;
    if (!prev || !curr || !out)
        return false;
    if (motech_interp_angle((float)prev->turn, (float)curr->turn, alpha, &turn) != MOTECH_OK ||
        motech_interp_angle((float)prev->wobble, (float)curr->wobble, alpha, &wobble) != MOTECH_OK)
        return false;
    *out = (PreviewSpinPose){.turn = turn, .wave = sinf(wobble)};
    return true;
}

#ifdef __cplusplus
}
#endif
#endif
