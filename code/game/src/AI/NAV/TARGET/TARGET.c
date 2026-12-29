#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/REC.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "FX/TARGET.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/LEVEL_ACTOR.H"
#include "PORT/TRIAL_PARTNER.H"

extern CVector3 *Scaled_GetControllerPosition(AiController *controller);
extern s32 Scaled_MatchesBehaviorStateFilter(AiController *controller);
extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);

static inline LevelActor *setSelectedTarget(AiController *controller, LevelActor *target) {
    ((controller->target) = (target));
#line 14
    return target;
}

/**
 * Tells whether a player is on the side of a bot: the partner of its Trial, or a member of its team.
 * @param controller The AI of the bot.
 * @param other The player.
 * @return True for one it does not fight.
 */
static bool isOnSide(const AiController *controller, SharedPlayer *other) {
    SharedPlayer *own = controller->player;
    const bool team = g_gameSettings.counters.teams != 0 && own->record->rank == other->record->rank;
    return team || Player_AreTrialPair(own, other);
}

/* Drops the current target when its player is dead, stunned or (in team play) on our team, then picks the
   preferred candidate, the nearest candidate or keeps the current one, and copies its position. The partner of a Trial and
   its human count as one team in every match. */
s32 Target_UpdateTargetSelection(void *object) {
    AiController *controller = object;
    CVector3 *position;
    SharedPlayer *linked;
    SharedPlayer *alternate;
    f32 linkedDistance;
    f32 alternateDistance;
    s32 index;
    LevelActor *target;

    position = Scaled_GetControllerPosition(controller);
    if (((void *)(controller->target))!= NULL) {
#line 31
        linked = ((SharedPlayer *)(((LevelActor *)(controller->target))->behavior.animation));
#line 32
        if (linked->health == 0) {
            ((controller->target) = (void *)(0));
#line 34
        }
        if (linked->fxFlags & 0x20U) {
            ((controller->target) = (void *)(0));
#line 37
        }
        if (isOnSide(controller, linked)) {
            controller->target = NULL;
#line 41
        }
        if (((void *)(controller->target))!= NULL) {
#line 44
            linked = ((SharedPlayer *)(((LevelActor *)(controller->target))->behavior.animation));
#line 45
            linkedDistance = Graphu64_GetPointDistance(&position->x, &linked->actor.position0.x);
        } else {
            linked = NULL;
            linkedDistance = 0.0f;
        }
    } else {
        linked = NULL;
        linkedDistance = 0.0f;
    }
    if (((void *)(controller->preferred))!= NULL && ((u32)((LevelActor *)(controller->preferred))->flags & 0x300000U)) {
#line 55
        alternate = ((SharedPlayer *)(((LevelActor *)(controller->preferred))->behavior.animation));
#line 56
        alternateDistance = Graphu64_GetPointDistance(&position->x, &alternate->actor.position0.x);
    } else {
        alternate = NULL;
        alternateDistance = 0.0f;
    }
    if (Scaled_MatchesBehaviorStateFilter(controller) == 0 || linked == NULL) {
        if (Target_CountAcceptedTargets(controller) == 0) {
            ((controller->target) = (void *)(0));
#line 64
            return 1;
        }
        if (alternate != NULL && Target_IsPreferredTargetAccepted(controller) != 0) {
            ((controller->target) = ((LevelActor *)alternate));
#line 68
            controller->targetPosition.x = alternate->actor.position0.x;
            target = (LevelActor *)alternate;
        } else {
            index = Target_FindNearestFlaggedTarget(controller);
            if (index < 0) {
                controller->target = NULL;
                return 1;
            }
            target = setSelectedTarget(controller, ((LevelActor *)(controller->candidates[index])));
#line 73
            controller->targetPosition.x = target->position0.x;
        }
    } else if (alternate != NULL && alternateDistance <= linkedDistance) {
        ((controller->target) = ((LevelActor *)alternate));
#line 77
        controller->targetPosition.x = alternate->actor.position0.x;
        target = (LevelActor *)alternate;
    } else {
        index = Target_FindNearestFlaggedTarget(controller);
        if (index != -1 && (f32)controller->candidateDistances[index] < linkedDistance) {
            target = setSelectedTarget(controller, ((LevelActor *)(controller->candidates[index])));
#line 83
            controller->targetPosition.x = target->position0.x;
        } else if (controller->state == 1 && 3072.0f < linkedDistance) {
            ((controller->target) = (void *)(0));
#line 86
            return 1;
        } else {
            target = ((LevelActor *)(controller->target));
#line 89
            controller->targetPosition.x = target->position0.x;
        }
    }
    controller->targetPosition.y = target->position0.y;
    controller->targetPosition.z = target->position0.z;
    return 1;
}

/* Returns 1 when the preferred target is one of the accepted candidates. */
s32 Target_IsPreferredTargetAccepted(AiController *controller) {
    s32 i;

    if (((void *)(controller->preferred))== NULL) {
#line 102
        return 0;
    }
    for (i = 0; i < 10; i++) {
        if (((uintptr_t)(controller->candidates[i]))== ((uintptr_t)(controller->preferred)) && controller->candidateAccepted[i] != 0) {
#line 106
            return 1;
        }
    }
    return 0;
}

/* Counts the candidate slots that hold a target and are accepted. */
s32 Target_CountAcceptedTargets(AiController *controller) {
    s32 count;
    s32 i;

    count = 0;
    if (controller->candidateCount == 0) {
        return 0;
    }
    i = 0;
    do {
        if (((void *)(controller->candidates[i]))!= NULL && controller->candidateAccepted[i] != 0) {
#line 124
            count += 1;
        }
        i += 1;
    } while (i < 10);
    return count;
}

/* Returns the index of the nearest accepted candidate whose flags allow targeting, or -1. */
s32 Target_FindNearestFlaggedTarget(AiController *controller) {
    f32 distance;
    f32 unset;
    f32 nearest;
    s32 count;
    u32 mask;
    s32 found;
    s32 i;

    found = -1;
    nearest = -1.0f;
    i = 0;
    if (controller->candidateCount > 0) {
        mask = 0x300000U;
        unset = nearest;
        count = controller->candidateCount;
        do {
            if ((u32)((LevelActor *)(controller->candidates[i]))->flags & mask) {
#line 150
                distance = (f32)controller->candidateDistances[i];
                if ((distance < nearest || nearest == unset) && controller->candidateAccepted[i] != 0) {
                    nearest = distance;
                    found = i;
                }
            }
            i += 1;
        } while (i < count);
    }
    return found;
}
