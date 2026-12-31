#ifndef WEAPON_HOLDER_H
#define WEAPON_HOLDER_H

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"

/**
 * Gives the player who holds a weapon body, so a sound its animation makes is that player's own.
 * @param object A game object, or null.
 * @return The player, null for any object that is not the weapon in the hands of a player.
 */
static inline const SharedPlayer *Weapon_Holder(const void *object) {
    enum { KIND_ACTOR = 1, OF_PLAYER = 0x300000 };
    const LevelActor *actor = object;
    if (actor == NULL || actor->kind != KIND_ACTOR || ((u32)actor->flags & (u32)OF_PLAYER) == 0U) {
        return NULL;
    }
    const SharedPlayer *player = actor->behavior.animation;
    return player != NULL && actor == &player->weapon ? player : NULL;
}

#endif
