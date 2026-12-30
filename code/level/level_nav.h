/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The navigation graph of a pack arena: the points, links and sight table that the bots read, built
 * from navmesh.bin, spawns.json and waypoints.json of the arena. */
#ifndef LEVEL_NAV_H
#define LEVEL_NAV_H

#include <stddef.h>

#include <motech/nav.h>

#include "level/level_build.h"

/* out[0] points, out[1] links, out[2] vision. nav receives the navmesh they were built from, freed with motech_nav_destroy,
 * and null on a failure. */
int LevelNav_Build(const LevelSource *source, const LevelMesh *mesh, LevelBytes out[3], MoTechNavMesh **nav, char *why,
                   size_t capacity);

/**
 * Hides each arena of a pack that has a place, such as a waypoint, which no polygon of its navmesh takes, so that no menu
 * offers it and no match opens it. Meant for the second look at a pack.
 * @param vfs The file system of the pack.
 * @param pack The pack.
 * @param why Receives the reason of a refusal of the whole pack.
 * @param capacity Size of why.
 * @return False when memory ran out.
 */
bool LevelNav_HideUnplaced(MoTechVfs *vfs, const Pack_Additive *pack, char *why, size_t capacity);

/**
 * Finds where a body that walks to a point has to head for, when the straight way is not it: the next corner of the floor, or
 * the floor itself for a body that was pushed off it.
 * @param nav The navmesh.
 * @param from The feet of the body, in game units.
 * @param to The point.
 * @param out Receives the place to head for, in game units.
 * @return False when the body may walk straight on, or no floor leads there.
 */
bool LevelNav_Toward(const MoTechNavMesh *nav, const float from[3], const float to[3], float out[3]);

#endif
