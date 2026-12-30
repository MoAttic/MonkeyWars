#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "AI/NAV/CROWD.H"
#include "AI/NAV/BEHAVIOR_STATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/REC.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FX/TARGET.H"
#include "TYPES.H"
#include "stddef.h"
#include "PORT/TRIAL_PARTNER.H"

#include <math.h>

extern CVector3 *Scaled_GetControllerPosition(AiController *controller);
extern s32 Scaled_MatchesBehaviorStateFilter(AiController *controller);
extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);

enum {
    NO_CANDIDATE = -1,
    ACTOR_OF_PLAYER = 0x300000
};

/* How far a target may get from a bot that follows it. */
static const f32 FOLLOW_REACH = 3072.0f;

static SharedPlayer *playerOf(void *actor) {
    return ((LevelActor *)actor)->behavior.animation;
}

static f32 distanceTo(CVector3 *position, SharedPlayer *player) {
    return Graphu64_GetPointDistance(&position->x, &player->actor.position0.x);
}

static s32 isPlayerActor(const void *actor) {
    return ((u32)((const LevelActor *)actor)->flags & (u32)ACTOR_OF_PLAYER) != 0U;
}

/* Whether a bot may keep fighting a player: it lives, is not cloaked, is not the bot's Trial partner and is on no team with
 * the bot. */
static s32 canFight(const AiController *controller, const SharedPlayer *player) {
    if (player->health == 0 || ((u32)player->fxFlags & (u32)PLAYER_FX_CLOAKED) != 0U) {
        return 0;
    }
    if (Player_AreTrialPair(controller->player, player)) {
        return 0;
    }
    return g_gameSettings.counters.teams == 0 ||
           ((SharedPlayer *)controller->player)->record->rank != player->record->rank;
}

/* The target of a bot that has none: the preferred one, else the nearest of those it accepts. */
static LevelActor *pickTarget(AiController *controller, SharedPlayer *preferred) {
    if (Target_CountAcceptedTargets(controller) == 0) {
        return NULL;
    }
    if (preferred != NULL && Target_IsPreferredTargetAccepted(controller) != 0) {
        return &preferred->actor;
    }
    const s32 nearest = Target_FindNearestFlaggedTarget(controller);
    if (nearest == NO_CANDIDATE) {
        return NULL;
    }
    return controller->candidates[nearest];
}

/* How far a candidate counts for a bot. */
static f32 candidateDistance(const AiController *controller, s32 index) {
    return Nav_CrowdTargetDistance(controller, controller->candidates[index], (f32)controller->candidateDistances[index]);
}

/* The target of a bot that fights one: another that is nearer, else the same until it gets out of reach. */
static LevelActor *keepTarget(AiController *controller, SharedPlayer *current, SharedPlayer *preferred) {
    CVector3 *position = Scaled_GetControllerPosition(controller);
    const f32 distance = distanceTo(position, current);
    if (preferred != NULL && distanceTo(position, preferred) <= distance) {
        return &preferred->actor;
    }
    const s32 nearest = Target_FindNearestFlaggedTarget(controller);
    if (nearest != NO_CANDIDATE && candidateDistance(controller, nearest) < Nav_CrowdTargetDistance(controller, current, distance)) {
        return controller->candidates[nearest];
    }
    if (controller->state == BEHAVIOR_FOLLOW_TARGET && FOLLOW_REACH < distance) {
        return NULL;
    }
    return controller->target;
}

/* Decides whom a bot fights and copies where that player is. Always returns 1. */
s32 Target_UpdateTargetSelection(void *object) {
    AiController *controller = object;
    SharedPlayer *current = NULL;
    SharedPlayer *preferred = NULL;

    if (controller->target != NULL && canFight(controller, playerOf(controller->target))) {
        current = playerOf(controller->target);
    }
    if (controller->preferred != NULL && isPlayerActor(controller->preferred)) {
        preferred = playerOf(controller->preferred);
    }
    LevelActor *target;
    if (current == NULL || Scaled_MatchesBehaviorStateFilter(controller) == 0) {
        target = pickTarget(controller, preferred);
    } else {
        target = keepTarget(controller, current, preferred);
    }
    controller->target = target;
    if (target != NULL) {
        controller->targetPosition = target->position0;
    }
    return 1;
}

/* Returns 1 when the preferred target is one of the accepted candidates. */
s32 Target_IsPreferredTargetAccepted(AiController *controller) {
    if (controller->preferred == NULL) {
        return 0;
    }
    for (s32 i = 0; i < AI_CANDIDATE_SLOTS; i++) {
        if (controller->candidates[i] == controller->preferred && controller->candidateAccepted[i] != 0) {
            return 1;
        }
    }
    return 0;
}

/* Counts the candidate slots that hold a target and are accepted. */
s32 Target_CountAcceptedTargets(AiController *controller) {
    s32 count = 0;
    if (controller->candidateCount == 0) {
        return 0;
    }
    for (s32 i = 0; i < AI_CANDIDATE_SLOTS; i++) {
        if (controller->candidates[i] != NULL && controller->candidateAccepted[i] != 0) {
            count += 1;
        }
    }
    return count;
}

/* Returns the index of the nearest accepted candidate that is a player and that a crowd left free, or -1. The first of two as
 * near is taken. */
s32 Target_FindNearestFlaggedTarget(AiController *controller) {
    s32 found = NO_CANDIDATE;
    f32 nearest = INFINITY;
    for (s32 i = 0; i < controller->candidateCount; i++) {
        if (controller->candidateAccepted[i] == 0 || !isPlayerActor(controller->candidates[i])) {
            continue;
        }
        if (Nav_CrowdTargetTaken(controller, controller->candidates[i], (f32)controller->candidateDistances[i])) {
            continue;
        }
        const f32 distance = candidateDistance(controller, i);
        if (distance < nearest) {
            nearest = distance;
            found = i;
        }
    }
    return found;
}
