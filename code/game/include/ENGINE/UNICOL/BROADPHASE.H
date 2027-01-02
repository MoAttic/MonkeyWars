/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Broadphase of a swept body against triangles, and the list of what stands on its way. It takes plain floats and no type of
 * a game. A test here may only drop a triangle that the exact test would refuse too, so a caller gets the same contact,
 * bit for bit, with or without it. A number that is not finite drops nothing.
 */
#ifndef ENGINE_UNICOL_BROADPHASE_H
#define ENGINE_UNICOL_BROADPHASE_H
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/** A box along the axes. */
typedef struct BroadBox {
    float low[3], high[3];
    float margin; /* that of the body it was made for */
} BroadBox;

/** The upright body that a sweep moves: spheres of one radius, the centres from low to high over the swept point. */
typedef struct BroadBody {
    float radius;
    float low, high;
    float slack; /* how far behind its start the exact test still takes a contact */
    float margin; /* the length that the rounding of the exact test may move a point, above 0 */
} BroadBody;

/** The rounding of a far coordinate grows with it. */
#define BROAD_ROUNDING_SHARE 1e-5f
/** A sphere meets a plane one radius from its centre, and the corner of a triangle up to the root of two radii from there. */
#define BROAD_SPHERE_REACH 2.4143f
/** The square of the tilt that rounding gives a normal is at most this share. */
#define BROAD_TILT_SHARE 1e-11f

/**
 * Gives the box that holds every point of a triangle the sweep of a body can touch.
 * @param from The start of the swept point.
 * @param to Its end.
 * @param body The body around the point.
 * @return The box, grown by what the rounding can add.
 */
static inline BroadBox Broad_SweptBox(const float from[3], const float to[3], BroadBody body) {
    const float around = body.radius * BROAD_SPHERE_REACH + body.slack + body.margin;
    const float below[3] = {0.0f, fminf(body.low, body.high), 0.0f};
    const float above[3] = {0.0f, fmaxf(body.low, body.high), 0.0f};
    BroadBox box;
    box.margin = body.margin;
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
 * Tells whether a sweep misses a triangle for sure. The rounded normal of a sliver tilts so far that the exact test can find a
 * contact beside the triangle, so a sliver is never dropped.
 * @param box The box of the sweep.
 * @param a The first corner.
 * @param b The second corner.
 * @param c The third corner.
 * @return True for a triangle that the exact test would refuse.
 */
static inline bool Broad_SweepMisses(const BroadBox *box, const float a[3], const float b[3], const float c[3]) {
    if (!Broad_TriangleApart(box, a, b, c)) {
        return false;
    }
    const float first[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float second[3] = {c[0] - b[0], c[1] - b[1], c[2] - b[2]};
    const float cross[3] = {first[1] * second[2] - first[2] * second[1], first[2] * second[0] - first[0] * second[2],
                            first[0] * second[1] - first[1] * second[0]};
    const float one = first[0] * first[0] + first[1] * first[1] + first[2] * first[2];
    const float two = second[0] * second[0] + second[1] * second[1] + second[2] * second[2];
    const float area = cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2];
    return area * box->margin * box->margin > one * two * (one + two) * BROAD_TILT_SHARE;
}

/** One object on the way of a sweep, and the part of the way where the sweep meets it. */
typedef struct BroadHit {
    void *object;
    float at;
} BroadHit;

/** The hits a list holds before it asks for memory. It is no limit. */
enum { BROAD_HITS_INLINE = 64 };

/** The objects on the way of one sweep, as many as there are. The list points into itself, so it is never copied. */
typedef struct BroadHits {
    BroadHit *items;
    size_t count, capacity;
    BroadHit first[BROAD_HITS_INLINE];
} BroadHits;

/**
 * Starts an empty list.
 * @param hits The list.
 */
static inline void Broad_HitsStart(BroadHits *hits) {
    hits->items = hits->first;
    hits->count = 0;
    hits->capacity = BROAD_HITS_INLINE;
}

/**
 * Adds an object, and doubles the room when it is full.
 * @param hits The list.
 * @param object The object.
 * @param at The part of the way where the sweep meets it.
 * @return False when no memory is left. The list is then as it was.
 */
static inline bool Broad_HitsAdd(BroadHits *hits, void *object, float at) {
    if (hits->count == hits->capacity) {
        const size_t bytes = hits->count * sizeof *hits->items;
        BroadHit *const grown = hits->capacity <= SIZE_MAX / 2 / sizeof *grown ? malloc(bytes * 2) : NULL;
        if (grown == NULL) {
            return false;
        }
        memcpy(grown, hits->items, bytes);
        if (hits->items != hits->first) {
            free(hits->items);
        }
        hits->items = grown;
        hits->capacity *= 2;
    }
    hits->items[hits->count++] = (BroadHit){object, at};
    return true;
}

/**
 * Gives the memory of a list back and leaves it empty.
 * @param hits The list.
 */
static inline void Broad_HitsEnd(BroadHits *hits) {
    if (hits->items != hits->first) {
        free(hits->items);
    }
    Broad_HitsStart(hits);
}

#endif
