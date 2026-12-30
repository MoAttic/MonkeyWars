/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The game side of the things of a pack arena: its kill boxes. */
#include <stdint.h>

#include "COMMON/SHAREDPLAYER.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "level/level_things.h"

enum { KILL_BOX_HAZARD = 27 };

extern void G_LevelThingsKill(SharedPlayer *player);

/** A fighter with its feet in a kill box takes damage equal to its health. Once dead it has none to take. */
void G_LevelThingsKill(SharedPlayer *player) {
    const float feet[3] = {player->actor.position0.x, player->actor.position0.y, player->actor.position0.z};

    if (player->health > 0 && LevelThings_Kills(feet)) {
        Player_ApplyPlayerDamage(player, player, player->health, 0, KILL_BOX_HAZARD);
    }
}
