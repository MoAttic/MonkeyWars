/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every bot takes the nearest target, the shortest route and the cheapest pickup. With many fighters those are the same for most
 * of them, so they pile up. Here each choice counts who is there already. It reads the match. All it keeps is the step a bot was turned from. */
#include "AI/NAV/CROWD.H"
#include "AI/NAV/MANEUVER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"

#include <math.h>

extern CNavData g_navigationGraph;
extern NavigationSearchNode *Portal_FindSearchNode(void *graph, s32 key);

enum {
    ORIGINAL_FIGHTERS = 4,
    ENOUGH_OPPONENTS = 2, /* bots on one target that are enough for it */
    ON_GROUND = 7,
    CLIMB_OR_SWIM = 0x3000,
    STATE_CLIMB = 15,
    STATE_DEAD = 18,
    NO_NODE = -1
};

static const f32 OCCUPIED_COST = 600.0f;    /* twelve metres of detour for each fighter on a node */
static const f32 OPPONENT_WEIGHT = 0.5f;    /* what each opponent of a target adds to its distance */
static const f32 CLOSE_TARGET = 512.0f;     /* a bot fights a target this near whoever else does */
static const f32 KEEP_APART = 250.0f;       /* five metres */
static const f32 OTHER_FLOOR = 125.0f;      /* over a jump and a step */
static const f32 HEAD_ON = 0.7f;            /* the cosine from which another fighter stands in the way */
static const f32 HALF_TURN = 3.1415927f;
static const f32 GOLDEN_ANGLE = 2.3999632f; /* sends fighters that stand in one spot to different sides */
static const f32 LEAST_PUSH = 0.05f;

/* A direction over the ground. */
typedef struct Way {
    f32 x, z;
} Way;

static bool lives(const SharedPlayer *player) {
    return player->health > 0 && player->actionState != STATE_DEAD;
}

bool Nav_IsCrowd(void) {
    return g_gameSession.menu[0].m_ActiveList.count > ORIGINAL_FIGHTERS;
}

/* The brain of a bot that lives and is not the one that asks, or null. */
static const AiController *otherBrain(const AiController *controller, const SharedPlayer *player) {
    const AiController *brain = player->aiController;
    if (brain == controller || !lives(player)) {
        return nullptr;
    }
    return brain;
}

static void addCost(s32 key) {
    NavigationSearchNode *node = key == NO_NODE ? nullptr : Portal_FindSearchNode(&g_navigationGraph, key);
    if (node != nullptr) {
        node->extra += OCCUPIED_COST;
    }
}

void Nav_AddCrowdCosts(const AiController *controller) {
    if (!Nav_IsCrowd()) {
        return;
    }
    for (const SharedPlayer *player = g_transientPlayerList; player != nullptr; player = player->next) {
        const AiController *other = otherBrain(controller, player);
        if (other == nullptr) {
            continue;
        }
        addCost(other->current);
        if (player->computerControlled == 0) {
            continue;
        }
        if (other->queue[0] != other->current) {
            addCost(other->queue[0]);
        }
        addCost(other->routeGoal);
    }
}

/* Counts the other bots that fight a target. */
static s32 opponentsOf(const AiController *controller, const void *target) {
    s32 count = 0;
    for (const SharedPlayer *player = g_transientPlayerList; player != nullptr; player = player->next) {
        const AiController *other = otherBrain(controller, player);
        if (other != nullptr && player->computerControlled != 0 && other->target == target) {
            count += 1;
        }
    }
    return count;
}

f32 Nav_CrowdTargetDistance(const AiController *controller, const void *target, f32 distance) {
    if (!Nav_IsCrowd()) {
        return distance;
    }
    const s32 opponents = opponentsOf(controller, target);
    return distance * (1.0f + OPPONENT_WEIGHT * (f32)opponents);
}

bool Nav_CrowdTargetTaken(const AiController *controller, const void *target, f32 distance) {
    if (!Nav_IsCrowd() || distance < CLOSE_TARGET) {
        return false;
    }
    if (controller->attackedTimer > 0 && controller->lastAttacker == target) {
        return false;
    }
    return opponentsOf(controller, target) >= ENOUGH_OPPONENTS;
}

static f32 distanceTo(const CVector3 *from, const CVector3 *to) {
    return hypotf(hypotf(from->x - to->x, from->y - to->y), from->z - to->z);
}

static const CVector3 *placeOf(s32 node) {
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, node);
    return &point->position;
}

f32 Nav_CrowdRoomAt(const AiController *controller, s32 node) {
    const CVector3 *place = placeOf(node);
    f32 room = INFINITY;
    for (const SharedPlayer *player = g_transientPlayerList; player != nullptr; player = player->next) {
        const AiController *other = otherBrain(controller, player);
        if (other == nullptr) {
            continue;
        }
        room = fminf(room, distanceTo(place, &player->actor.position0));
        const s32 goal = other->routeGoal;
        if (player->computerControlled != 0 && goal >= 0 && goal < g_navigationGraph.m_nNavNodes) {
            room = fminf(room, distanceTo(place, placeOf(goal)));
        }
    }
    return room;
}

/* Whether a bot walks on the ground. Then it is free to step aside. */
static bool walks(const SharedPlayer *player) {
    const u32 motion = (u32)player->actor.motionState;
    if ((motion & (u32)CLIMB_OR_SWIM) != 0U || (motion & (u32)ON_GROUND) == 0U) {
        return false;
    }
    return player->actionState != STATE_CLIMB && lives(player);
}

/* Whether the link a bot follows needs an exact step: it takes a run for a jump, climbs, or waits for a lift. */
static bool needsItsWay(const AiController *controller) {
    if (controller->queue[0] == NO_NODE) {
        return false;
    }
    if (controller->holdMovement != 0 || controller->linkTraversalPhase != 0) {
        return true;
    }
    return controller->jumpLinkActive != 0 || controller->kindFourLinkActive != 0;
}

/* Adds what one near fighter pushes: more the nearer it is, and to the right of one in the way, so both go round each other. */
static void addPush(Way *push, const SharedPlayer *player, const SharedPlayer *other, Way step) {
    const CVector3 *from = &other->actor.position0;
    const CVector3 *at = &player->actor.position0;
    Way away = {at->x - from->x, at->z - from->z};
    const f32 distance = hypotf(away.x, away.z);
    if (distance >= KEEP_APART || fabsf(at->y - from->y) >= OTHER_FLOOR) {
        return;
    }
    if (distance < 1.0f) {
        const f32 angle = GOLDEN_ANGLE * (f32)player->playerIndex;
        away = (Way){sinf(angle), cosf(angle)};
    } else {
        away = (Way){away.x / distance, away.z / distance};
    }
    const f32 weight = 1.0f - distance / KEEP_APART;
    push->x += away.x * weight;
    push->z += away.z * weight;
    if (-(step.x * away.x + step.z * away.z) > HEAD_ON) {
        push->x += step.z * weight;
        push->z -= step.x * weight;
    }
}

/* Clamps a turned step to the full stick, or to what the behavior asked for where that was more. */
static f32 withinStick(f32 value, f32 asked) {
    const f32 most = fmaxf(1.0f, fabsf(asked));
    return fminf(fmaxf(value, -most), most);
}

void Nav_EndStepAside(AiController *controller) {
    SharedPlayer *player = controller->player;
    if (controller->steppedAside == 0) {
        return;
    }
    player->liftInput = controller->askedLift;
    player->strafe = controller->askedStrafe;
    controller->steppedAside = 0;
}

void Nav_KeepApart(AiController *controller) {
    SharedPlayer *player = controller->player;
    if (!Nav_IsCrowd() || !walks(player) || needsItsWay(controller)) {
        return;
    }
    const f32 ahead = player->actor.yaw - HALF_TURN;
    const Way facing = {sinf(ahead), cosf(ahead)};
    const Way right = {facing.z, -facing.x};
    const f32 lift = player->liftInput;
    const f32 strafe = player->strafe;
    const Way step = {facing.x * lift + right.x * strafe, facing.z * lift + right.z * strafe};
    Way push = {0.0f, 0.0f};
    for (const SharedPlayer *other = g_transientPlayerList; other != nullptr; other = other->next) {
        if (other == player || &other->actor == controller->target || !lives(other)) {
            continue;
        }
        addPush(&push, player, other, step);
    }
    const f32 strength = hypotf(push.x, push.z);
    if (strength < LEAST_PUSH || !Nav_HasRoomToward(controller, atan2f(push.x, push.z))) {
        return;
    }
    const f32 share = 1.0f / fmaxf(1.0f, strength);
    controller->askedLift = lift;
    controller->askedStrafe = strafe;
    controller->steppedAside = 1;
    player->liftInput = withinStick(lift + share * (push.x * facing.x + push.z * facing.z), lift);
    player->strafe = withinStick(strafe + share * (push.x * right.x + push.z * right.z), strafe);
}
