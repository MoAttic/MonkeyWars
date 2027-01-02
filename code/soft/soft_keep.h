/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lit walls that the software picture keeps. A baked wall has the same light in every
 * picture, but where a shot or a shadow reaches it. So it is lit once without those, in small tiles
 * laid over its texture, and later pictures draw the tiles as they draw a texture. The stretches
 * that are reached are lit as if nothing was kept (Soft_IsStirred). All pixels come from the same
 * code (soft_shade.c, soft_light.c).
 *
 * A tile is made by the first pixel that needs it, in the one of several sizes that gives about a
 * texel for a pixel there. A triangle gets its tiles the second time that it is seen with the same
 * light, so a wall whose light or texture moves is never kept. All tiles lie in one pool whose size
 * follows the picture. A wall that finds no room in it is lit like any other.
 */
#ifndef SOFT_KEEP_H
#define SOFT_KEEP_H

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#include "soft/soft_light.h"
#include "soft/soft_setup.h"

/** The texels of a tile in a row of the pool, and those of them that no other tile has. The last
 * column and the last row are the first ones of the next tiles, so a mix of four reads one tile. */
enum { TILE_SIDE = 32, TILE_OWN = TILE_SIDE - 1, TILE_TEXELS = TILE_SIDE * TILE_SIDE };
/** The sizes that a triangle has tiles in. Each has half the texels of the one before. */
enum { KEPT_LEVELS = 14 };
/** What Soft_KeepTile gives when the pool has no room. */
enum { NO_TILE = -1 };

/** One size of a kept triangle: a texel is a coordinate times scale, less origin. */
typedef struct KeptLevel {
    float scale[2], origin[2];
    uint32_t columns, rows; /* of tiles */
    uint32_t first;         /* the place of the first tile in the list of the triangle */
} KeptLevel;

/** A wall triangle that was seen before. */
typedef struct Kept {
    uint64_t key;
    uint32_t seen; /* the picture that it was seen in last */
    uint32_t levels;
    KeptLevel level[KEPT_LEVELS];
    Triangle laid; /* the triangle over its texture, in texels of the first level */
    LitTriangle face;
    atomic_uint *tiles; /* the place of each tile in the pool, nullptr for a triangle seen once */
    uint32_t tile_count;
} Kept;

/** A place in the pool. */
typedef struct PoolTile {
    atomic_uint *owner; /* of the triangle that has it, nullptr for a free one */
    atomic_uint seen;   /* the picture that read it last */
} PoolTile;

/** The walls that are kept. Zero before the first picture. */
typedef struct SoftKeep {
    Kept **table; /* by their key, nullptr where none is */
    size_t room, count;
    uint32_t *pool; /* TILE_TEXELS for each tile */
    PoolTile *tiles;
    uint32_t *free_tiles; /* the places that no triangle has */
    atomic_int free_count;
    uint32_t tile_count;
    size_t pixels; /* of the picture */
    uint32_t frame;
} SoftKeep;

/** A triangle that asks for its tiles. */
typedef struct KeepAsk {
    const Paint *paint;
    const Lighting *lighting;
    const LitTriangle *face;
    const Point *corner; /* the three of it, before any cut */
    uint64_t batch;      /* what Soft_KeepBatch gave */
} KeepAsk;

/**
 * Begins a picture. Lets go of walls that were not seen for long, and of tiles when few are free.
 * @param keep The walls.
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
 * Finds a triangle, or notes it for the next time.
 * @param keep The walls.
 * @param ask The triangle.
 * @return It, or nullptr when it is not kept, or not yet. It is then lit as any other.
 */
Kept *Soft_KeepFind(SoftKeep *keep, const KeepAsk *ask);

/**
 * Gives a tile, and makes it when it is missing. The threads of a picture may call it at once.
 * @param canvas The band that reads the tile, for the walls, the light and the faces.
 * @param triangle A triangle on the screen that is kept.
 * @param number The place of the tile in the list of the triangle.
 * @param level Its level.
 * @return Its place in the pool, or NO_TILE.
 */
int32_t Soft_KeepTile(const Canvas *canvas, const Triangle *triangle, uint32_t number,
                      uint32_t level);

/**
 * Frees every wall and leaves the list zero.
 * @param keep The walls.
 */
void Soft_KeepFree(SoftKeep *keep);

#endif
