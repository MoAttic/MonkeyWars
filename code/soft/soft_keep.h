/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lit surfaces that the software picture keeps. A triangle of a baked wall that no shot
 * and no shadow reaches has the same light in every picture. It is lit once, into an image laid
 * over its texture, and later pictures draw that image as they draw any texture. The pixels come
 * from the same code that lights the picture (soft_shade.c, soft_light.c).
 *
 * An image is made the second time that its triangle is asked for with the same light. So a wall
 * whose light or texture moves is never kept. An image has the size that the nearest corner of its
 * triangle shows on the screen. What all images may hold follows the size of the picture.
 */
#ifndef SOFT_KEEP_H
#define SOFT_KEEP_H

#include <stddef.h>
#include <stdint.h>

#include "motech/workers.h"
#include "soft/soft_light.h"
#include "soft/soft_setup.h"

/** One kept triangle, and one that is still to be made (soft_keep.c). */
typedef struct Kept Kept;
typedef struct KeepJob KeepJob;

/** The surfaces that are kept. Zero before the first picture. */
typedef struct SoftKeep {
    Kept **table; /* by their key, nullptr where none is */
    size_t room, count;
    KeepJob *jobs;
    size_t job_count, job_room;
    size_t bytes;  /* of all images */
    size_t pixels; /* of the picture */
    uint32_t frame;
} SoftKeep;

/** A triangle that asks for its image. */
typedef struct KeepAsk {
    const Paint *paint;
    const Lighting *lighting;
    const LitTriangle *face;
    const Point *corner; /* the three of it, before any cut */
    float focal;         /* the pixels that a length of one takes at a distance of one */
    uint64_t batch;      /* what Soft_KeepBatch gave */
} KeepAsk;

/** Where a triangle lies in its image. */
typedef struct KeptPlace {
    const SoftImage *image;
    float uv[CORNERS][2];
} KeptPlace;

/**
 * Begins a picture and lets go of images that were not seen for long, or sooner when they hold more
 * than the picture may keep.
 * @param keep The surfaces.
 * @param pixels The pixels of the picture.
 */
void Soft_KeepFrame(SoftKeep *keep, size_t pixels);

/**
 * Names all that a batch gives the light of its walls.
 * @param paint The state of the batch.
 * @param lighting Its light.
 * @return A hash.
 */
uint64_t Soft_KeepBatch(const Paint *paint, const Lighting *lighting);

/**
 * Finds the image of a triangle, or plans it.
 * @param keep The surfaces.
 * @param ask The triangle. Only lights of the level reach it, and no shadow.
 * @param out Receives its place.
 * @return False for a triangle that is not kept, or not yet. It is then lit as any other.
 */
bool Soft_KeepFind(SoftKeep *keep, const KeepAsk *ask, KeptPlace *out);

/**
 * Makes the images that were planned.
 * @param keep The surfaces.
 * @param lightings The list that the paint of each planned triangle names its light in.
 * @param workers The threads.
 * @param alone The calling thread makes all of them.
 */
void Soft_KeepMake(SoftKeep *keep, const Lighting *lightings, const MoTechWorkers *workers,
                   bool alone);

/**
 * Frees every surface and leaves the list zero.
 * @param keep The surfaces.
 */
void Soft_KeepFree(SoftKeep *keep);

#endif
