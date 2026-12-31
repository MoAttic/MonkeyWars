/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Builds a pack arena into the section byte forms the game's level decoders read, and keeps what
 * the sections cannot hold. The units of code/level take pack files and give bytes or answers. They
 * include no header of the game. */
#ifndef LEVEL_BUILD_H
#define LEVEL_BUILD_H

#include <stddef.h>
#include <stdint.h>

#include <motech/pack.h>

#include "assets/pack_additive.h"
#include "assets/pack_arena.h"
#include "renderer/r_rig.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Game units in a metre of a pack file. */
constexpr float LEVEL_UNITS_PER_METRE = 50.0f;

/* A pack is right handed and the space of the game is its mirror in x. Every place of an arena goes
 * through this pair. A direction turns its x over too, a heading its sign. */
static inline void Level_ToUnits(const float metres[3], float units[3]) {
    units[0] = -metres[0] * LEVEL_UNITS_PER_METRE;
    units[1] = metres[1] * LEVEL_UNITS_PER_METRE;
    units[2] = metres[2] * LEVEL_UNITS_PER_METRE;
}

static inline void Level_ToMetres(const float units[3], float metres[3]) {
    metres[0] = -units[0] / LEVEL_UNITS_PER_METRE;
    metres[1] = units[1] / LEVEL_UNITS_PER_METRE;
    metres[2] = units[2] / LEVEL_UNITS_PER_METRE;
}

/** A box of a pack in game units. The mirror swaps its ends in x. */
static inline void Level_BoxToUnits(const float low[3], const float high[3], float unit_low[3], float unit_high[3]) {
    Level_ToUnits((const float[3]){high[0], low[1], low[2]}, unit_low);
    Level_ToUnits((const float[3]){low[0], high[1], high[2]}, unit_high);
}

/** A collision triangle in game units, its winding turned so that its front stays its front. */
static inline void Level_TriangleToUnits(const Pack_CollisionMesh *solid, uint32_t index, float corner[3][3]) {
    for (int c = 0; c < 3; ++c)
        Level_ToUnits(solid->verts[solid->tris[index][(3 - c) % 3]], corner[c]);
}

/**
 * Turns the lamps and suns of a pack arena's rig, already in world units, into the game's space. The rig of a
 * cartridge level is in that space and stays.
 * @param id The level id the rig was loaded for.
 * @param rig The rig.
 */
void Level_MirrorRig(uint32_t id, R_Rig *rig);

/** The level sections, in the numbering of the game. */
enum {
    LEVEL_INFO,
    LEVEL_COLLISION,
    LEVEL_PATHS,
    LEVEL_ACTORS,
    LEVEL_GRID,
    LEVEL_SCENE,
    LEVEL_SKY,
    LEVEL_LINKS,
    LEVEL_TITLE,
    LEVEL_NAV_POINTS,
    LEVEL_NAV_LINKS,
    LEVEL_NAV_VISION,
    LEVEL_VISIBILITY,
    LEVEL_PARTS /* 13 */
};

/** A growing byte buffer. */
typedef struct LevelBytes {
    uint8_t *data;
    size_t size, capacity;
    bool failed; /* memory ran out, checked once at the end */
} LevelBytes;

/**
 * Appends bytes.
 * @param out The buffer.
 * @param bytes The bytes, or null to append zeros.
 * @param size Their count.
 */
void Level_Put(LevelBytes *out, const void *bytes, size_t size);

/**
 * Writes size, count and the rows. planes turns the rows into byte planes.
 * @param out The buffer.
 * @param rows The rows, unused when count is 0.
 * @param row_size Bytes of one row.
 * @param count Number of rows.
 * @param planes True to store byte 0 of every row, then byte 1 of every row, and so on.
 */
void Level_Leaf(LevelBytes *out, const void *rows, uint32_t row_size, uint32_t count, bool planes);

/**
 * Writes count, count + 1 offsets and the children, each padded to 8 bytes.
 * @param out The buffer.
 * @param children The children in order. One that failed fails out.
 * @param count Number of children.
 */
void Level_Directory(LevelBytes *out, const LevelBytes *children, uint32_t count);

/**
 * Frees a buffer and zeros it.
 * @param bytes The buffer.
 */
void Level_BytesFree(LevelBytes *bytes);

/* What every builder reads. */
typedef struct LevelSource {
    MoTechVfs *vfs;
    const Pack_Arena *arena;
    const Pack_ArenaFile *file;
    const R_Rig *rig;      /* the light and fog overlay of the arena */
    float low[3], high[3]; /* the bounds of spawns.json, metres */
} LevelSource;

typedef struct Level Level;
typedef struct LevelMesh LevelMesh;

/**
 * Reads and builds a pack arena.
 * @param vfs The mounted pack.
 * @param level A level id of a pack arena.
 * @param out Receives the arena, given back with Level_Close. Null on failure.
 * @param why Receives one line with the file and the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int Level_Open(MoTechVfs *vfs, uint32_t level, Level **out, char *why, size_t capacity);

/**
 * Releases an arena. It is no longer the one in play.
 * @param level The arena, or null.
 */
void Level_Close(Level *level);

/**
 * Gives the bytes of a section.
 * @param level The arena.
 * @param section LEVEL_INFO to LEVEL_VISIBILITY.
 * @return The bytes, or null outside that range.
 */
const LevelBytes *Level_Section(const Level *level, int section);

/**
 * @param level The arena.
 * @return The catalog entry the arena was opened from.
 */
const Pack_Arena *Level_ArenaOf(const Level *level);

/**
 * @param level The arena.
 * @return Its solid mesh.
 */
const LevelMesh *Level_Mesh(const Level *level);

/**
 * @param level The arena.
 * @return Its navmesh, for LevelNav_Toward.
 */
const struct MoTechNavMesh *Level_Nav(const Level *level);

/* The pack arena the game runs, null on a cartridge level. Cache_LevelOpen and Cache_LevelClose set
 * it. */
const Level *Level_InPlay(void);

/**
 * @param level The pack arena the game runs from now on, or null.
 */
void Level_SetInPlay(const Level *level);

#ifdef __cplusplus
}
#endif

#endif
