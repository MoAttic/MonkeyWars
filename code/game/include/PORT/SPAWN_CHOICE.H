/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_SPAWN_CHOICE_H
#define PORT_SPAWN_CHOICE_H
/**
 * @module Which place a fighter of a crowded match gets, apart from the game that asks (PORT/SPAWN_CROWD.H). It
 * draws among the places farthest from trouble, so nobody can wait at the next one, and the seed of the match decides
 * the draw.
 */
#include "COMMON/VECTOR3.H"

#include <stdbool.h>

#include "motech/rng.h"

enum {
    SPAWN_SMALL_MATCH = 4, /* more fighters than this are a crowd on any arena */
    SPAWN_STARTS_MOST = 64 /* the most start places of one arena */
};

/** Two fighters stand in each other when they are closer than this across the floor. In world units, as all below. */
constexpr float SPAWN_CLEAR_ACROSS = 102.4f;
/** And closer than this in height. */
constexpr float SPAWN_CLEAR_HEIGHT = 204.8f;
/** A living fighter in the match. */
typedef struct SpawnOther {
    CVector3 at;
    bool foe; /* a team mate takes room and is no threat */
} SpawnOther;

/** The question: the places of the arena and everybody who lives. */
typedef struct SpawnQuestion {
    const CVector3 *starts;
    int startCount; /* 1 to SPAWN_STARTS_MOST */
    const CVector3 *floor; /* more places a fighter can stand on, for when every start place is taken */
    int floorCount;
    const SpawnOther *others;
    int otherCount;
    /** Tells whether the other of an index sees a place. Null while nobody can see. */
    bool (*seen)(void *game, int other, CVector3 at);
    void *game;
} SpawnQuestion;

/** The answer. */
typedef struct SpawnPlace {
    CVector3 at;
    int start;   /* the start place it is or lies beside, which gives the heading */
    bool beside; /* it lies on the floor near the start place */
    bool shared; /* somebody stands there, since the arena has no free place */
} SpawnPlace;

/**
 * Tells whether a match is a crowd: more fighters than SPAWN_SMALL_MATCH, or more than the arena has start places.
 *
 * @param fighters Everybody in play, the dead too.
 * @param starts The start places.
 * @return True for a crowd.
 */
bool SpawnChoice_IsCrowd(int fighters, int starts);

/**
 * Draws a place. The free start places come first, best those that no foe is near or sees, then those one sees, then
 * those with a foe near. Among the best sort it draws one of the three farthest from the nearest foe, or from anybody
 * while no foe lives. Places as far as the third join the draw, and places under half as far as the first stay out of
 * it. With every start place taken it draws in the same way among the free places on the floor near the farthest ones.
 *
 * @param question The question.
 * @param random The generator of the match. A shared place draws nothing.
 * @return The place.
 */
SpawnPlace SpawnChoice_Draw(const SpawnQuestion *question, MoTechRng *random);
#endif
