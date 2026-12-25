/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The navigation graph of a pack arena: the points, links and sight table that the bots read, built
 * from navmesh.bin, spawns.json and waypoints.json of the arena. */
#ifndef LEVEL_NAV_H
#define LEVEL_NAV_H

#include <stddef.h>

#include "level/level_build.h"

/* out[0] points, out[1] links, out[2] vision. */
int LevelNav_Build(const LevelSource *source, const LevelMesh *mesh, LevelBytes out[3], char *why,
                   size_t capacity);

#endif
