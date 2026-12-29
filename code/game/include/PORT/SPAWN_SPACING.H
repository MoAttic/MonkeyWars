/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_SPAWN_SPACING_H
#define PORT_SPAWN_SPACING_H
/**
 * @module Where a fighter of a crowded match comes back: a match with more fighters than a split screen holds. A smaller
 * match keeps the place the game picks on its own. No choice here draws a random number.
 */
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR3.H"

#include <stdbool.h>

/** A match with more fighters than this is crowded. */
#define SPAWN_CROWD_FIGHTERS 4
/** The most start places of one arena a choice looks at. */
#define SPAWN_PADS_MAX 64
/** Two fighters whose middles are closer than this across the floor stand in each other. In world units. */
#define SPAWN_CLEAR_DISTANCE 102.4f
/** And closer than this in height. */
#define SPAWN_CLEAR_HEIGHT 204.8f
/** An opponent closer than this contests a place. */
#define SPAWN_CONTEST_DISTANCE 512.0f
/** The distance between two rings of places beside a start place. */
#define SPAWN_RING_DISTANCE 128.0f
/** How many rings are tried. */
#define SPAWN_RINGS 4
/** The most a floor beside a start place may rise or fall between two looks at it. */
#define SPAWN_FLOOR_STEP 64.0f

/** A living fighter that a new one has to stand clear of. */
typedef struct SpawnFighter {
    CVector3 position;
    bool opponent; /* a team mate takes room and is no threat */
} SpawnFighter;

/** What a choice asks of the arena in play. */
typedef struct SpawnArena {
    /** Gives the height of the floor under a place, false where there is none. */
    bool (*floor)(void *context, const CVector3 *at, float *height);
    /** Tells whether an opponent sees a place. Null where nothing can be asked. */
    bool (*seen)(void *context, int fighter, const CVector3 *at);
    /** Tells whether a wall stands between a start place and a place beside it. Null where nothing can be asked. */
    bool (*walled)(void *context, const CVector3 *from, const CVector3 *to);
    void *context;
} SpawnArena;

/** A chosen place. */
typedef struct SpawnSpot {
    CVector3 position;
    int pad;     /* the start place it is, or stands beside. It gives the heading. */
    bool beside; /* it is not the start place itself */
} SpawnSpot;

/**
 * Picks a place no other fighter stands in. A free start place wins: one that no opponent contests or sees before one that
 * an opponent sees, and either before a contested one, the farthest from its nearest opponent first and the later one on a
 * tie. With every start place taken it takes a free place on the floor beside one. Only a floor without any such room
 * gives the start place with the most of it.
 *
 * @param starts The start places.
 * @param startCount How many, 1 to SPAWN_PADS_MAX.
 * @param fighters The living fighters in play, the new one left out.
 * @param fighterCount How many.
 * @param arena The arena.
 * @return The place.
 */
SpawnSpot SpawnSpacing_Choose(const CVector3 *starts, int startCount, const SpawnFighter *fighters, int fighterCount,
                              const SpawnArena *arena);

/**
 * Tells whether the match in play is crowded.
 *
 * @return True for a multiplayer match of more than SPAWN_CROWD_FIGHTERS fighters.
 */
bool G_SpawnCrowded(void);

/**
 * Picks the place of a fighter that comes back into a crowded match.
 *
 * @param player The fighter. Its floor may be changed, so it must be stood on the place next.
 * @param starts The start places.
 * @param startCount How many, 1 to SPAWN_PADS_MAX.
 * @return The place.
 */
SpawnSpot G_SpawnRespawnSpot(SharedPlayer *player, const CVector3 *starts, int startCount);

/**
 * Picks the place of a fighter while a crowded match is set up. The arena is not whole yet, so no sight line is asked for.
 *
 * @param player The fighter.
 * @param starts The start places.
 * @param startCount How many, 1 to SPAWN_PADS_MAX.
 * @param placed The fighters that have their places.
 * @param places Those places.
 * @param placedCount How many.
 * @return The place.
 */
SpawnSpot G_SpawnStartSpot(const SharedPlayer *player, const CVector3 *starts, int startCount,
                           const SharedPlayer *const *placed, const CVector3 *places, int placedCount);
#endif
