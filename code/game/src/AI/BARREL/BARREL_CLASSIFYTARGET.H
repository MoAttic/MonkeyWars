#ifndef BARREL_CLASSIFYTARGET_H
#define BARREL_CLASSIFYTARGET_H

/* What an actor with a tracker is aiming at, shared by the goal, aim and target-info states. */

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"

/* Whether a player has the actor in its sights: its weapon is locked on to it. */
static inline bool Barrel_IsInSightsOf(const LevelActor *actor, const LevelActor *candidate) {
    if (((u32)candidate->flags & 0x300000U) == 0U) {
        return false;
    }
    const SharedPlayer *player = candidate->behavior.animation;
    return (const LevelActor *)player->controllerOwner == actor && player->icons == 2;
}

/* Kinds: 0 a target, 1 one that is aimed at precisely, 2 the tracker's own entry, 3 the home point, 4 a route point,
 * 5 and 7 targets of those definitions, 6 an actor with no health. */
static inline s32 Barrel_ClassifyTarget(const LevelActor *actor, const struct Dest *tracker, const LevelActor *target) {
    if (tracker->health == 0) {
        return 6;
    }
    if (target == 0) {
        return tracker->routeCursor.state != 0 ? 4 : 3;
    }
    if (target == (const LevelActor *)tracker->animation) {
        return 2;
    }
    if (*((const s32 *)target->definition) == 5) {
        return 5;
    }
    if (target->type == 1615) {
        return 7;
    }
    if (g_world.visibilityEnabled != 0) {
        return 0;
    }
    const bool marked = ((u32)actor->renderFlags & 2U) != 0U && actor->type != 202;
    return Barrel_IsInSightsOf(actor, target) || marked ? 1 : 0;
}

#endif
