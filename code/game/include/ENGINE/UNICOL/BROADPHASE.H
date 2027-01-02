/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Broadphase of a swept body against triangles. It takes plain floats and no type of a game, so another engine can take
 * the file as it is. A test here may only drop a triangle that the exact test would refuse too, so a caller gets the same contact,
 * bit for bit, with or without it. A number that is not finite drops nothing.
 */
#ifndef ENGINE_UNICOL_BROADPHASE_H
#define ENGINE_UNICOL_BROADPHASE_H
#include <math.h>
#include <stdbool.h>

/** A box along the axes. */
typedef struct BroadBox {
    float low[3], high[3];
} BroadBox;

/** The upright body that a sweep moves: spheres of one radius, the centres from low to high over the swept point. */
typedef struct BroadBody {
    float radius;
    float low, high;
    float slack; /* how far behind its start the exact test still takes a contact */
} BroadBody;

/** The share of a coordinate, and the least length, that the rounding of the exact test may move a point. */
#define BROAD_ROUNDING_SHARE 1e-5f
#define BROAD_ROUNDING_LEAST 1.0f
/** A sphere meets a plane one radius from its centre, and the corner of a triangle up to the root of two radii from there. */
#define BROAD_SPHERE_REACH 2.4143f
/** The square of the least height of a triangle over its longest edge whose normal the rounding cannot tilt by more than the least
 * length above. */
#define BROAD_SLIVER_SHARE 1e-11f

/**
 * Gives the box that holds every point of a triangle the sweep of a body can touch.
 * @param from The start of the swept point.
 * @param to Its end.
 * @param body The body around the point.
 * @return The box, grown by what the rounding can add.
 */
static inline BroadBox Broad_SweptBox(const float from[3], const float to[3], BroadBody body) {
    const float around = body.radius * BROAD_SPHERE_REACH + body.slack + BROAD_ROUNDING_LEAST;
    const float below[3] = {0.0f, fminf(body.low, body.high), 0.0f};
    const float above[3] = {0.0f, fmaxf(body.low, body.high), 0.0f};
    BroadBox box;
    for (int axis = 0; axis < 3; ++axis) {
        const float low = (from[axis] < to[axis] ? from[axis] : to[axis]) + below[axis];
        const float high = (from[axis] < to[axis] ? to[axis] : from[axis]) + above[axis];
        const float grown = around + (fabsf(low) + fabsf(high)) * BROAD_ROUNDING_SHARE;
        box.low[axis] = low - grown;
        box.high[axis] = high + grown;
    }
    return box;
}

/**
 * Tells whether all corners of a triangle lie past one side of a box.
 * @param box The box.
 * @param a The first corner.
 * @param b The second corner.
 * @param c The third corner.
 * @return True when the triangle cannot meet the box.
 */
static inline bool Broad_TriangleApart(const BroadBox *box, const float a[3], const float b[3], const float c[3]) {
    bool apart = false;
    for (int axis = 0; axis < 3; ++axis) {
        const float low = box->low[axis], high = box->high[axis];
        apart |= (a[axis] < low) & (b[axis] < low) & (c[axis] < low);
        apart |= (a[axis] > high) & (b[axis] > high) & (c[axis] > high);
    }
    return apart;
}

/**
 * Tells whether the rounded normal of a triangle stands true enough for the box to speak for the exact test. The normal of a sliver
 * tilts so far that the exact test can find a contact beside the triangle.
 * @param first One edge.
 * @param second The next edge.
 * @param cross The cross product of both, before it is scaled.
 * @return True for a triangle that the box may drop.
 */
static inline bool Broad_NormalHolds(const float first[3], const float second[3], const float cross[3]) {
    const float one = first[0] * first[0] + first[1] * first[1] + first[2] * first[2];
    const float two = second[0] * second[0] + second[1] * second[1] + second[2] * second[2];
    const float area = cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2];
    return area > one * two * (one + two) * BROAD_SLIVER_SHARE;
}

#endif
