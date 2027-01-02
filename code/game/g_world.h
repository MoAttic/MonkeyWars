/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef G_WORLD_H
#define G_WORLD_H
/**
 * @module The lists of the world record that take as many things as a scene holds: its movers, its loaded sectors and its
 * drawables. A list grows to the most a frame has needed and keeps that room, so a frame like the one before allocates
 * nothing. The room goes with the level.
 */

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"

/** Lists an actor among those that a sweep can hit. */
void G_WorldAddMover(Shared_World *world, LevelActor *actor);

/** Keeps an instance for the pass after the opaque ones. */
void G_WorldAddDrawable(Shared_World *world, void *instance);

/**
 * Gives the sector at a place of the list, and makes room for it. The caller fills it and sets the counts.
 * @param place At most one past the last sector filled.
 * @return The sector, which stays there until the list grows again.
 */
WorldSector *G_WorldSectorAt(Shared_World *world, s32 place);

/** Empties the three lists and frees their room. */
void G_WorldFreeLists(Shared_World *world);

#endif
