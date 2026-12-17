#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "FX/TARGET.H"
#include "TYPES.H"
#include "stddef.h"

extern CVector3 *Scaled_GetControllerPosition(AiController *controller);
extern s32 Scaled_MatchesBehaviorStateFilter(AiController *controller);
extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);

static inline AiTarget *setSelectedTarget(AiController *controller, AiTarget *target) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(controller->target, target);
#else
#line 13
    controller->target = target;
#endif
#line 14
    return target;
}

/* Drops the current target when its player is dead, stunned or (in team play) on our team, then picks the
   preferred candidate, the nearest candidate or keeps the current one, and copies its position. */
s32 Target_UpdateTargetSelection(void *object) {
    AiController *controller = object;
    CVector3 *position;
    Player *linked;
    Player *alternate;
    f32 linkedDistance;
    f32 alternateDistance;
    s32 index;
    AiTarget *target;

    position = Scaled_GetControllerPosition(controller);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(controller->target, void *)!= NULL) {
#else
#line 30
    if (controller->target != NULL) {
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
        linked = GUEST_GET(GUEST_GET(controller->target, AiTarget *)->player, Player *);
#else
#line 31
        linked = controller->target->player;
#endif
#line 32
        if (linked->health == 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(controller->target, 0);
#else
#line 33
            controller->target = NULL;
#endif
#line 34
        }
        if (linked->reactionFlags & 0x20) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(controller->target, 0);
#else
#line 36
            controller->target = NULL;
#endif
#line 37
        }
        if (g_gameSettings.counters.teams != 0) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(GUEST_GET(controller->player, Player *)->profile, AiProfile *)->team == GUEST_GET(linked->profile, AiProfile *)->team) {
#else
#line 39
            if (controller->player->profile->team == linked->profile->team) {
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(controller->target, 0);
#else
#line 40
                controller->target = NULL;
#endif
#line 41
            }
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(controller->target, void *)!= NULL) {
#else
#line 43
        if (controller->target != NULL) {
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
            linked = GUEST_GET(GUEST_GET(controller->target, AiTarget *)->player, Player *);
#else
#line 44
            linked = controller->target->player;
#endif
#line 45
            linkedDistance = Graphu64_GetPointDistance(&position->x, &linked->pos.x);
        } else {
            linked = NULL;
            linkedDistance = 0.0f;
        }
    } else {
        linked = NULL;
        linkedDistance = 0.0f;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(controller->preferred, void *)!= NULL && (GUEST_GET(controller->preferred, AiTarget *)->flags & 0x300000)) {
#else
#line 54
    if (controller->preferred != NULL && (controller->preferred->flags & 0x300000)) {
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
        alternate = GUEST_GET(GUEST_GET(controller->preferred, AiTarget *)->player, Player *);
#else
#line 55
        alternate = controller->preferred->player;
#endif
#line 56
        alternateDistance = Graphu64_GetPointDistance(&position->x, &alternate->pos.x);
    } else {
        alternate = NULL;
        alternateDistance = 0.0f;
    }
    if (Scaled_MatchesBehaviorStateFilter(controller) == 0 || linked == NULL) {
        if (Target_CountAcceptedTargets(controller) == 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(controller->target, 0);
#else
#line 63
            controller->target = NULL;
#endif
#line 64
            return 1;
        }
        if (alternate != NULL && Target_IsPreferredTargetAccepted(controller) != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(controller->target, (AiTarget *)alternate);
#else
#line 67
            controller->target = (AiTarget *)alternate;
#endif
#line 68
            controller->targetPosition.x = alternate->pos.x;
            target = (AiTarget *)alternate;
        } else {
            index = Target_FindNearestFlaggedTarget(controller);
#if __SIZEOF_POINTER__ > 4
            target = setSelectedTarget(controller, GUEST_GET(controller->candidates[index], AiTarget *));
#else
#line 72
            target = setSelectedTarget(controller, controller->candidates[index]);
#endif
#line 73
            controller->targetPosition.x = target->position.x;
        }
    } else if (alternate != NULL && alternateDistance <= linkedDistance) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(controller->target, (AiTarget *)alternate);
#else
#line 76
        controller->target = (AiTarget *)alternate;
#endif
#line 77
        controller->targetPosition.x = alternate->pos.x;
        target = (AiTarget *)alternate;
    } else {
        index = Target_FindNearestFlaggedTarget(controller);
        if (index != -1 && (f32)controller->candidateDistances[index] < linkedDistance) {
#if __SIZEOF_POINTER__ > 4
            target = setSelectedTarget(controller, GUEST_GET(controller->candidates[index], AiTarget *));
#else
#line 82
            target = setSelectedTarget(controller, controller->candidates[index]);
#endif
#line 83
            controller->targetPosition.x = target->position.x;
        } else if (controller->state == 1 && 3072.0f < linkedDistance) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(controller->target, 0);
#else
#line 85
            controller->target = NULL;
#endif
#line 86
            return 1;
        } else {
#if __SIZEOF_POINTER__ > 4
            target = GUEST_GET(controller->target, AiTarget *);
#else
#line 88
            target = controller->target;
#endif
#line 89
            controller->targetPosition.x = target->position.x;
        }
    }
    controller->targetPosition.y = target->position.y;
    controller->targetPosition.z = target->position.z;
    return 1;
}

/* Returns 1 when the preferred target is one of the accepted candidates. */
s32 Target_IsPreferredTargetAccepted(AiController *controller) {
    s32 i;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(controller->preferred, void *)== NULL) {
#else
#line 101
    if (controller->preferred == NULL) {
#endif
#line 102
        return 0;
    }
    for (i = 0; i < 10; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(controller->candidates[i])== GUEST_GET_WORD(controller->preferred) && controller->candidateAccepted[i] != 0) {
#else
#line 105
        if (controller->candidates[i] == controller->preferred && controller->candidateAccepted[i] != 0) {
#endif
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
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(controller->candidates[i], void *)!= NULL && controller->candidateAccepted[i] != 0) {
#else
#line 123
        if (controller->candidates[i] != NULL && controller->candidateAccepted[i] != 0) {
#endif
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
    s32 mask;
    s32 found;
    s32 i;

    found = -1;
    nearest = -1.0f;
    i = 0;
    if (controller->candidateCount > 0) {
        mask = 0x300000;
        unset = nearest;
        count = controller->candidateCount;
        do {
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_GET(controller->candidates[i], AiTarget *)->flags & mask) &&
#else
#line 149
            if ((controller->candidates[i]->flags & mask) &&
#endif
#line 150
                ((distance = (f32)controller->candidateDistances[i], distance < nearest) || (nearest == unset)) &&
                (controller->candidateAccepted[i] != 0)) {
                nearest = distance;
                found = i;
            }
            i += 1;
        } while (i < count);
    }
    return found;
}
