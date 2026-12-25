/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The game side of the things of a pack arena: its kill boxes and its lifts. */
#include <stdint.h>

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "PORT/PACK_AUDIO.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "level/level_things.h"

enum { KILL_BOX_HAZARD = 27 };

extern void G_LevelThingsKill(SharedPlayer *player);
extern void G_LevelThingsLift(LevelActor *mover, struct Dest *rider);

/** A fighter with its feet in a kill box takes damage equal to its health. Once dead it has none to take. */
void G_LevelThingsKill(SharedPlayer *player) {
    const float feet[3] = {player->actor.position0.x, player->actor.position0.y, player->actor.position0.z};

    if (player->health > 0 && LevelThings_Kills(feet)) {
        Player_ApplyPlayerDamage(player, player, player->health, 0, KILL_BOX_HAZARD);
    }
}

/** After a platform of a pack arena moved: keeps its offset for the draw and plays its cue when it starts or stops. */
void G_LevelThingsLift(LevelActor *mover, struct Dest *rider) {
    uint32_t lift;

    if (!LevelThings_LiftOf((uint32_t)(mover - (LevelActor *)g_world.actors), &lift)) {
        return;
    }
    /* The mesh of the arena is the lift that is seen. The platform actor only carries the fighters. */
    mover->behavior.draw = nullptr;
    const float offset[3] = {rider->previousPosition.x - rider->positionA0.x,
                             rider->previousPosition.y - rider->positionA0.y,
                             rider->previousPosition.z - rider->positionA0.z};
    LevelThings_LiftSet(lift, offset);
    /* States 1 and 3 are the way out and the way back. */
    if (LevelThings_LiftRuns(lift, rider->state == 1 || rider->state == 3)) {
        G_PackLevelCue("lift", mover->position0, (intptr_t)mover);
    }
}
