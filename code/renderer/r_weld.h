/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weld of level geometry.
 *
 * A cartridge level is placed props: model quads scaled onto a placement lattice of 5.12 game units (the height step, five
 * of which make the 25.6 cell). The models miss that lattice by up to 0.19 units on an axis, so two neighbours that share
 * an edge on the console end a fraction of a unit apart here. The cartridge hid that under its coverage anti aliasing. A
 * GPU writes a pixel only when its centre is covered and leaves a thin line of the clear colour down the seam.
 *
 * A corner within R_WELD_REACH of the lattice lands exactly on it, twice. First in the prop's own scaled frame, so a piece
 * turned off the level axes gets its nominal size before it is turned and two turned neighbours agree. Then on the level,
 * so neighbours on the grid compute the same position bit for bit and the seam is watertight. The rule needs no neighbour:
 * equal inputs give equal outputs, and two corners near one lattice point meet there. */
#ifndef R_WELD_H
#define R_WELD_H

#include <math.h>
#include <stddef.h>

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

/* Places a level prop's corner by a column major matrix of scale, turn and translation, welded in the prop's scaled frame
 * and again on the level. An axis the matrix flattens places nothing. */
static inline void R_WeldPlace(const float m[16], const float from[3], float to[3])
{
    float turned[3] = {0.0f, 0.0f, 0.0f};
    for (int axis = 0; axis < 3; ++axis) {
        const float *column = m + (size_t)axis * 4u;
        const float scale = sqrtf(column[0] * column[0] + column[1] * column[1] + column[2] * column[2]);
        if (!(scale > 0.0f))
            continue;
        const float local = R_WeldAxis(from[axis] * scale);
        for (int k = 0; k < 3; ++k)
            turned[k] += column[k] / scale * local;
    }
    for (int k = 0; k < 3; ++k)
        to[k] = R_WeldAxis(turned[k] + m[12 + k]);
}

#endif
