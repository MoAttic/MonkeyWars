/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_FIGHTER_MOTION_H
#define PORT_FIGHTER_MOTION_H
/**
 * @module How a player moves, told from its action state as the animations of the cartridge tell it. The picture and the
 * sounds of a pack character read it here, so they agree.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/SHAREDPLAYER.H"

enum {
    FIGHTER_TREADS = 9,        /* the first action state in water: still at the top of it, then along, and the same under it */
    FIGHTER_FLOATS = 14,       /* the last one that shows the strokes: along without weight */
    FIGHTER_CLIMBS = 15,       /* on a ladder or a wall */
    FIGHTER_SUBMERGED = 0x1000 /* the bit of the motion state of a body under water. 0x2000 is the face of water below it */
};

/**
 * Tells whether a player holds on to a ladder or a wall.
 * @param player The player.
 * @return True in that action state alone.
 */
static inline bool Fighter_Climbs(const SharedPlayer *player) {
    return player->actionState == FIGHTER_CLIMBS;
}

/**
 * Tells whether a player swims: at the top of water, under it, and when something holds it there.
 * @param player The player.
 * @return True for one in water too deep to stand in.
 */
static inline bool Fighter_Swims(const SharedPlayer *player) {
    const bool strokes = player->actionState >= FIGHTER_TREADS && player->actionState <= FIGHTER_FLOATS;
    return strokes || ((uint32_t)player->actor.motionState & (uint32_t)FIGHTER_SUBMERGED) != 0;
}

#endif
