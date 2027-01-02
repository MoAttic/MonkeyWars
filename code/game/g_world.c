/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/g_world.h"

#include "PORT/GAME_FAIL.H"

#include <stddef.h>
#include <stdlib.h>

enum { FIRST_ROOM = 64 };

/* Gives a list with room for the entry at a place. The room doubles, so a list seldom moves. */
static void *with_room(void *list, s32 *capacity, s32 place, size_t size) {
    if (place < *capacity) {
        return list;
    }
    const size_t grown = *capacity ? (size_t)*capacity * 2u : FIRST_ROOM;
    void *moved = realloc(list, grown * size);
    if (moved == NULL) {
        /* invariant: the host holds a few bytes for each thing of a scene */
        G_Fatal("the world lists: out of memory for %zu entries", grown);
    }
    *capacity = (s32)grown;
    return moved;
}

void G_WorldAddInteractive(Shared_World *world, void *thing) {
    world->interactive = with_room((void *)world->interactive, &world->interactiveCapacity,
                                   world->interactiveCount, sizeof *world->interactive);
    world->interactive[world->interactiveCount++] = thing;
}

void G_WorldAddRegistered(Shared_World *world, void *actor) {
    world->registered = with_room((void *)world->registered, &world->registeredCapacity,
                                  world->registeredCount, sizeof *world->registered);
    world->registered[world->registeredCount++] = actor;
}

void G_WorldAddMover(Shared_World *world, LevelActor *actor) {
    world->movers = with_room((void *)world->movers, &world->moverCapacity, world->moverCount,
                              sizeof *world->movers);
    world->movers[world->moverCount++] = actor;
}

void G_WorldAddDrawable(Shared_World *world, void *instance) {
    world->drawables = with_room((void *)world->drawables, &world->drawableCapacity,
                                 world->drawableCount, sizeof *world->drawables);
    world->drawables[world->drawableCount++] = instance;
}

WorldSector *G_WorldSectorAt(Shared_World *world, s32 place) {
    world->sectors =
        with_room(world->sectors, &world->sectorCapacity, place, sizeof *world->sectors);
    return &world->sectors[place];
}

void G_WorldFreeLists(Shared_World *world) {
    free((void *)world->interactive);
    free((void *)world->registered);
    free((void *)world->movers);
    free((void *)world->drawables);
    free(world->sectors);
    world->interactive = NULL;
    world->registered = NULL;
    world->movers = NULL;
    world->drawables = NULL;
    world->sectors = NULL;
    world->interactiveCount = world->interactiveCapacity = 0;
    world->registeredCount = world->registeredCapacity = 0;
    world->moverCount = world->moverCapacity = 0;
    world->drawableCount = world->drawableCapacity = 0;
    world->sectorCount = world->sectorEntryCount = world->sectorCapacity = 0;
}
