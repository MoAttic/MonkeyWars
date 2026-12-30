/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every bot takes the shortest route and the cheapest pickup, and it keeps its distance to the one target it fights and to nobody
 * else. With many fighters the ways are the same for most of them, so they pile up. Here each choice counts who is there already.
 * The target stays the nearest one: a bot that fights a farther one lets the nearest come close. This reads the match. All it
 * keeps is the step a bot was turned from. */
#include "AI/NAV/CROWD.H"
#include "AI/NAV/SIGHT.H"
#include "AI/NAV/STALL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"

#include <math.h>

extern CNavData g_navigationGraph;
extern NavigationSearchNode *Portal_FindSearchNode(void *graph, s32 key);
extern CVector3 g_actorRadialDirections[8];
extern s32 Wheel_GetDirectionSector(f32 angle);

enum {
    ORIGINAL_FIGHTERS = 4,
    ON_GROUND = 7,
    CLIMB_OR_SWIM = 0x3000,
    STATE_CLIMB = 15,
    STATE_DEAD = 18,
    SECTORS = 8,
    NO_NODE = -1
};

static const f32 OCCUPIED_COST = 600.0f;    /* twelve metres of detour for each fighter on a node */
static const f32 KEEP_APART = 750.0f;       /* fifteen metres, about what a bot keeps to a target it shoots */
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

/* Whether a bot needs an exact step: it leaves the place it stalled at, takes a run for a jump, climbs, or waits for a lift. */
static bool needsItsWay(const AiController *controller) {
    if (controller->stalled != 0 || controller->stallEscapeFrames > 0) {
        return true;
    }
    if (controller->queue[0] == NO_NODE) {
        return false;
    }
    if (controller->holdMovement != 0 || controller->linkTraversalPhase != 0) {
        return true;
    }
    return controller->jumpLinkActive != 0 || controller->kindFourLinkActive != 0;
}

/* Adds what one near fighter pushes: more the nearer it is, and to the right of one in the way, so both go round each other. One
 * behind a wall is not near. */
static void addPush(Way *push, SharedPlayer *player, const SharedPlayer *other, Way step) {
    const CVector3 *from = &other->actor.position0;
    const CVector3 *at = &player->actor.position0;
    Way away = {at->x - from->x, at->z - from->z};
    const f32 distance = hypotf(away.x, away.z);
    if (distance >= KEEP_APART || fabsf(at->y - from->y) >= OTHER_FLOOR) {
        return;
    }
    if (!Nav_CanSeePlayer(player, other)) {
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

/* The way a player looks. */
static Way facingOf(const SharedPlayer *player) {
    const f32 ahead = player->actor.yaw - HALF_TURN;
    return (Way){sinf(ahead), cosf(ahead)};
}

/* The way that a stick leads a player who looks one way. */
static Way stepOf(Way facing, f32 lift, f32 strafe) {
    return (Way){facing.x * lift + facing.z * strafe, facing.z * lift - facing.x * strafe};
}

/* Holds another stick for one frame and keeps the one the behavior asked for. */
static void turnStick(AiController *controller, f32 lift, f32 strafe) {
    SharedPlayer *player = controller->player;
    controller->askedLift = player->liftInput;
    controller->askedStrafe = player->strafe;
    controller->steppedAside = 1;
    player->liftInput = lift;
    player->strafe = strafe;
}

f32 Nav_StepAngle(const SharedPlayer *player) {
    const Way step = stepOf(facingOf(player), player->liftInput, player->strafe);
    return atan2f(step.x, step.z);
}

void Nav_StepToward(AiController *controller, const CVector3 *point) {
    const SharedPlayer *player = controller->player;
    const Way facing = facingOf(player);
    const Way way = {point->x - player->actor.position0.x, point->z - player->actor.position0.z};
    const f32 length = fmaxf(1.0f, hypotf(way.x, way.z));
    turnStick(controller, (way.x * facing.x + way.z * facing.z) / length, (way.x * facing.z - way.z * facing.x) / length);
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

static f32 dotOf(Way a, Way b) {
    return a.x * b.x + a.z * b.z;
}

/* Finds the free side beside a blocked one that the push leads to most, so a bot goes on along a wall. Without one the way is zero. */
static Way wayAlongWall(AiController *controller, s32 blocked, Way push) {
    static const s32 turns[] = {1, SECTORS - 1};
    Way best = {0.0f, 0.0f};
    for (size_t i = 0; i < sizeof turns / sizeof *turns; ++i) {
        const s32 sector = (blocked + turns[i]) % SECTORS;
        const Way side = {g_actorRadialDirections[sector].x, g_actorRadialDirections[sector].z};
        if (dotOf(side, push) > dotOf(best, push) && Nav_IsSideClear(controller, sector)) {
            best = side;
        }
    }
    return best;
}

void Nav_KeepApart(AiController *controller) {
    SharedPlayer *player = controller->player;
    if (!Nav_IsCrowd() || !walks(player) || needsItsWay(controller)) {
        return;
    }
    const Way facing = facingOf(player);
    const Way right = {facing.z, -facing.x};
    const f32 lift = player->liftInput;
    const f32 strafe = player->strafe;
    const Way step = stepOf(facing, lift, strafe);
    Way push = {0.0f, 0.0f};
    for (const SharedPlayer *other = g_transientPlayerList; other != nullptr; other = other->next) {
        if (other == player || &other->actor == controller->target || !lives(other)) {
            continue;
        }
        addPush(&push, player, other, step);
    }
    const f32 strength = hypotf(push.x, push.z);
    if (strength < LEAST_PUSH) {
        return;
    }
    const f32 share = 1.0f / fmaxf(1.0f, strength);
    const f32 turnedLift = withinStick(lift + share * (push.x * facing.x + push.z * facing.z), lift);
    const f32 turnedStrafe = withinStick(strafe + share * (push.x * right.x + push.z * right.z), strafe);
    const Way turned = stepOf(facing, turnedLift, turnedStrafe);
    const f32 length = hypotf(turned.x, turned.z);
    if (length < LEAST_PUSH) {
        return;
    }
    const s32 sector = Wheel_GetDirectionSector(atan2f(turned.x, turned.z));
    if (Nav_IsSideClear(controller, sector)) {
        turnStick(controller, turnedLift, turnedStrafe);
        return;
    }
    const Way along = wayAlongWall(controller, sector, push);
    if (dotOf(along, push) > 0.0f) {
        const f32 pace = fminf(1.0f, length);
        turnStick(controller, pace * dotOf(along, facing), pace * dotOf(along, right));
    }
}
