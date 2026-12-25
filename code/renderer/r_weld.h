/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weld of level geometry.
 *
 * A cartridge level is placed props: model quads scaled onto a placement lattice of 5.12 game units (the height step, five
 * of which make the 25.6 cell). The models miss that lattice by up to 0.19 units on an axis, so two neighbours that share
 * an edge on the console end a fraction of a unit apart here. The cartridge hid that under its coverage anti aliasing. A
 * GPU writes a pixel only when its centre is covered and leaves a thin line of the clear colour down the seam.
 *
 * A placed corner within R_WELD_REACH of the lattice lands exactly on it, so the neighbours compute the same position and
 * the seam is watertight. The rule needs no neighbour: equal inputs give equal outputs, and two corners near one lattice
 * point meet there. */
#ifndef R_WELD_H
#define R_WELD_H

#include <math.h>

/* The placement lattice of the cartridge levels, in game units. */
#define R_WELD_STEP 5.12f
/* How far from the lattice a corner is still welded to it. */
#define R_WELD_REACH 0.3f

/* One coordinate, on the lattice when it lies within reach of it. */
static inline float R_WeldAxis(float at)
{
    const float line = rintf(at / R_WELD_STEP) * R_WELD_STEP;
    return fabsf(line - at) <= R_WELD_REACH ? line : at;
}

/* Welds a placed position, each axis by itself. */
static inline void R_Weld(float position[3])
{
    for (int axis = 0; axis < 3; ++axis)
        position[axis] = R_WeldAxis(position[axis]);
}

#endif
