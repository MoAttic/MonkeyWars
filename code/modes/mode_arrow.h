/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The arrow of Golden Arrow in the arena: where it lies, its picture and who reaches it. The match says only whether
 * it is at its place, carried or dropped.
 */
#ifndef MODES_MODE_ARROW_H
#define MODES_MODE_ARROW_H

#include <stdint.h>

#include "motech/gamemode.h"

struct SharedPlayer;
struct CPlayerPool_t;

enum {
    MODE_ARROW_OBJECT = 0,  /* the number of the arrow in the match */
    MODE_ARROW_MODEL = 3031 /* the flag of Capture the Flag stands for the arrow until it has a model of its own */
};

/** One place on the ground. */
typedef struct ModeArrowPlace {
    float x, y, z;
} ModeArrowPlace;

/**
 * Finds the place nearest to the middle of all, the first one on a tie. The arrow lies there at the start.
 * @param places The start places of the arena.
 * @param count How many there are, 1 or more.
 * @return The index of the place.
 */
uint32_t ModeArrow_Middle(const ModeArrowPlace *places, uint32_t count);

/** Forgets the arrow of the last match. */
void ModeArrow_Reset(void);

/** Tells whether a player stands at the arrow while it lies on the ground. */
bool ModeArrow_Reaches(const struct SharedPlayer *player);

/**
 * Follows the match for one frame: moves the arrow and shows or hides its picture.
 * @param arrow The arrow in the match.
 * @param world The players.
 * @param carrier The player that carries it, or nullptr.
 */
void ModeArrow_Follow(const MoTechGameObject *arrow, const struct CPlayerPool_t *world, const struct SharedPlayer *carrier);

#endif
