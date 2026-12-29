/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The baked navmesh of the arena in play, for the server commands that look at bots.
 */
#ifndef SV_NAV_FILE_H
#define SV_NAV_FILE_H

#include "COMMON/VECTOR3.H"
#include "motech/nav.h"
#include "motech/pack.h"

/**
 * Loads the navmesh of the arena in play. A refusal is named on stderr.
 *
 * @param vfs The mounted packs.
 * @return The mesh, freed with motech_nav_destroy. Null for an arena of the cartridge or a refusal.
 */
MoTechNavMesh *Sv_NavFileLoad(MoTechVfs *vfs);

/**
 * Turns a place in game units into metres.
 *
 * @param at The place.
 * @return The place in metres.
 */
MoTechVec3 Sv_NavMetres(CVector3 at);

/**
 * Finds the polygon under a body.
 *
 * @param mesh The mesh, or null.
 * @param at The place in metres.
 * @return The polygon, -1 for a place off the mesh.
 */
int Sv_NavPolygon(const MoTechNavMesh *mesh, MoTechVec3 at);

#endif
