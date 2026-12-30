/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The files of a pack arena: level.json, its solid mesh and its drawn scene.
 */
#ifndef PACK_ARENA_H
#define PACK_ARENA_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_scene.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What one surface number of a solid mesh means. */
typedef struct Pack_Surface { bool solid, wet; float water_y, damage; } Pack_Surface;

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

/** Everything the files of one arena directory hold. */
typedef struct Pack_ArenaFile {
    Pack_Surface *surfaces;
    uint32_t surface_count;
    Pack_CollisionMesh solid;
    Pack_Scene scene;
} Pack_ArenaFile;

/* directory is that of the arena. level.json, collision.bin and level.glb are read. */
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
