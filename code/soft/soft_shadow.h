/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shadow atlas of the software picture: the bodies of a frame as its lights see them,
 * one square for a light and a body (motech/shadow.h). The threads draw one square each. The atlas
 * has only the rows that hold a square. It remembers which of its blocks a body was drawn into, so
 * the next frame clears those alone. Beside it stands a coarse map of every square, which tells
 * without a look at the atlas where no shadow can fall.
 */
#ifndef SOFT_SHADOW_H
#define SOFT_SHADOW_H

#include <stddef.h>
#include <stdint.h>

#include "motech/shadow.h"
#include "motech/workers.h"
#include "renderer/r_public.h"
#include "soft/soft_image.h"

/** The cells on a side of the coarse map of a square, and all of them. */
enum { SHADOW_CELLS = 16, SQUARE_CELLS = SHADOW_CELLS * SHADOW_CELLS };

/** The texels on a side of a block. Every square begins and ends at the edge of one. */
enum { SHADOW_BLOCK = 16 };
static_assert(MOTECH_SHADOW_MIN_SIDE % SHADOW_BLOCK == 0);

/** What a question about the shadow of a square needs, found once for a frame. */
typedef struct SquareReach {
    /* How far a place moves when its point moves by one unit of the level: for each axis of clip
     * space before the divide, and for w. */
    float along[3], away;
    uint32_t columns[2], rows[2]; /* the first and the last cells that hold a part of the body */
    float nearest;                /* the nearest depth of the body, 1 in an empty square */
} SquareReach;

/** The atlas. It is zero before the first frame with a shadow. */
typedef struct SoftShadows {
    float *depth;    /* rows from the top, 1 where nothing casts */
    uint8_t *marked; /* 1 for each block that holds more than ones, in rows from the top */
    size_t room;
    uint32_t side;      /* texels in a row */
    float *cells;       /* SQUARE_CELLS for each square, with the nearest depth in each */
    SquareReach *reach; /* of each square */
    size_t squares;
} SoftShadows;

/** What casts. */
typedef struct SoftCasters {
    const R_CommandList *list; /* with its kept meshes resolved */
    const R_LightSet *set;     /* of the list, with at least one tile */
    const SoftImages *images;
    MoTechWorkers workers;
    bool alone; /* the calling thread draws all of it */
} SoftCasters;

/**
 * Draws every square of a frame.
 * @param shadows The atlas.
 * @param casters What casts.
 * @return False without memory.
 */
[[nodiscard]] bool Soft_ShadowsDraw(SoftShadows *shadows, const SoftCasters *casters);

/**
 * Tells whether the shadow of a square can fall on a stretch of pixels.
 * @param shadows The atlas.
 * @param tile The square.
 * @param number Its place in the light set.
 * @param a The place of the first pixel in the space of the lights. The others lie on the line to
 * b.
 * @param b The place of the last one.
 * @return False only when the square holds no light off any of them, whatever their normals are.
 */
bool Soft_ShadowFalls(const SoftShadows *shadows, const MoTechShadowTile *tile, size_t number,
                      const float a[3], const float b[3]);

/**
 * Frees an atlas and leaves it zero.
 * @param shadows The atlas.
 */
void Soft_ShadowsFree(SoftShadows *shadows);

#endif
