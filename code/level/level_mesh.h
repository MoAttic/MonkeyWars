/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The solid ground of a pack arena: the triangles of its collision mesh in game units, filed in a flat grid over x
 * and z, with walls raised on the open edges of its floors. */
#ifndef LEVEL_MESH_H
#define LEVEL_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_arena.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LevelMesh LevelMesh;

/** wall marks a triangle that stands on an open edge. It stops fighters, alive and
 * dead, and nothing else. climb marks a triangle of a surface to climb. water is the height of the water over the
 * triangle, or -INFINITY for a dry surface. */
typedef struct LevelTriangle { float v[3][3], normal[3], water; uint16_t surface; bool wall, climb; } LevelTriangle;

/** Builds the mesh from the solid surfaces of an arena. MOTECH_OK or MOTECH_ERR_NOMEM. */
int LevelMesh_Create(const Pack_ArenaFile *file, LevelMesh **out);
/** Releases a mesh. Null does nothing. */
void LevelMesh_Destroy(LevelMesh *mesh);
/** The triangles whose box meets the box, each once, in rising order. Returns how many there are, also past cap. */
size_t LevelMesh_Query(const LevelMesh *mesh, const float low[3], const float high[3], bool walls, uint32_t *out,
                       size_t cap);
/** The triangle of an index that a query gave. */
const LevelTriangle *LevelMesh_Triangle(const LevelMesh *mesh, uint32_t index);
/** True when a solid triangle, hit from either side, stands between the two points. */
bool LevelMesh_Blocked(const LevelMesh *mesh, const float from[3], const float to[3]);

#ifdef __cplusplus
}
#endif

#endif /* LEVEL_MESH_H */
