/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The files of a pack arena: level.json, its solid mesh, its lifts, its pads and its drawn scene.
 */
#ifndef PACK_ARENA_H
#define PACK_ARENA_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_scene.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What one surface number of a solid mesh means. A fighter climbs the upright faces of a climb surface. */
typedef struct Pack_Surface { bool solid, wet, climb; float water_y, damage; } Pack_Surface;

/* MTLM version 1: magic, version, vertex count, triangle count, f32 xyz, u32 abc, u16 surface. */
typedef struct Pack_CollisionMesh {
    float (*verts)[3];
    uint32_t vert_count;
    uint32_t (*tris)[3];
    uint16_t *surface;
    uint32_t tri_count;
    void *bytes; /* the whole file, which the nav reader hashes */
    size_t size;
} Pack_CollisionMesh;

/** A platform that moves between two stops. */
typedef struct Pack_Lift {
    uint32_t node;     /* index into scene.nodes */
    float stops[2][3]; /* the middle of the top of the deck, the place at rest first */
    float speed;       /* metres in a second */
    float rest[2];     /* seconds before it leaves and before it returns */
    bool ridden;       /* it leaves its place of rest only under a rider, and else on time alone */
    bool empty;        /* it returns only once nobody rides it, and else on time alone */
    Pack_CollisionMesh mesh;
} Pack_Lift;

/** A ladder that a bot takes: the floor before its foot and the floor behind its head. */
typedef struct Pack_Ladder { float foot[3], head[3]; } Pack_Ladder;

/** A box that sends a fighter who enters it to a place, where the fighter looks along yaw. */
typedef struct Pack_Teleporter { float low[3], high[3], destination[3], yaw; } Pack_Teleporter;

/** A box that throws a fighter who stands in it to a place. rise is how far the top of the flight is over its higher end. */
typedef struct Pack_Spring { float low[3], high[3], landing[3], rise; } Pack_Spring;

/** Everything the files of one arena directory hold. */
typedef struct Pack_ArenaFile {
    Pack_Surface *surfaces;
    uint32_t surface_count;
    Pack_CollisionMesh solid;
    Pack_Lift *lifts;
    uint32_t lift_count;
    Pack_Ladder *ladders;
    uint32_t ladder_count;
    Pack_Teleporter *teleporters;
    uint32_t teleporter_count;
    Pack_Spring *springs;
    uint32_t spring_count;
    Pack_Scene scene;
} Pack_ArenaFile;

/* directory is that of the arena. level.json, collision.bin, level.glb and the lift files are read. */
int Pack_ArenaLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity);

/* The surfaces and the solid mesh alone, which are all a plan needs. The drawn scene is many times larger. */
int Pack_ArenaSolidLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity);

/**
 * Releases an arena and zeros the struct.
 * @param file Arena to release.
 */
void Pack_ArenaFree(Pack_ArenaFile *file);

#ifdef __cplusplus
}
#endif

#endif
