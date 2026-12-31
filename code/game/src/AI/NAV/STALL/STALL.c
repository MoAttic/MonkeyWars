/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The progress watch of a routed bot. Every behavior that follows a route steers through Nav_SteerAlongRoute, so one watch
 * there covers a jump link that fails, a corner the bot walks against and a jump timer that fires on the spot.
 * In a crowd other fighters push a bot about at a wall, so there it also may not stay in a wider circle for long, and a bot that
 * fights is watched too. */
#include "AI/NAV/STALL.H"
#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/CROWD.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"

#include <math.h>

extern CNavData g_navigationGraph;
extern CVector3 g_actorRadialDirections[8];
extern NavigationSearchNode *Portal_FindSearchNode(void *graph, s32 key);
extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *position);
extern s32 Portal_FindLinkIndex(CNavData *graph, s32 from, s32 to);
extern s32 Portal_IsNodeMovementBlocked(void *graph, void *actor, s32 node); /* answers 1 for a free way */
extern s32 Wheel_GetDirectionSector(f32 angle);
extern void Scaled_ClearNodeQueue(AiController *controller);
extern void Wheel_MeasureWheelReach(SharedPlayer *player, s32 wheel);
extern void Wheel_MeasureWheelClearance(SharedPlayer *player, s32 wheel);

enum {
    STALL_FRAMES = 60, /* two seconds of think frames in one place */
    WAIT_FRAMES = 900, /* thirty seconds: longer than any platform takes to go and come back */
    LINGER_FRAMES = 150, /* five seconds in the wider circle */
    PRESS_FRAMES = 30,   /* one second against a wall in a fight */
    PRESS_EASES = 2,     /* a frame that moves the body makes up for two that did not */
    ESCAPE_FRAMES = 30,
    AVOID_FRAMES = 300,
    NEW_GOAL_ATTEMPT = 2, /* the first stall looks for another way, the next one for another goal */
    JUMP_ATTEMPT = 6, /* every side was tried on foot by then */
    SECTORS = 8,
    ESCAPE_TURNS = 5,
    PRESS_JUMP = 0x10,
    SWIMS = 0x1000,
    CLIMBS = 0x2000,
    CLIMB_OR_SWIM = SWIMS + CLIMBS,
    POINT_IN_WATER = 0x10 + 0x20, /* on its surface or under it */
    ON_GROUND = 7,
    STATE_CLIMB = 15,
    WALK_LINK = 1,
    STATE_DEAD = 18
};

static const f32 PROGRESS_RADIUS = 100.0f;
static const f32 LINGER_RADIUS = 300.0f; /* six metres */
static const f32 PRESS_STEP = 3.0f;      /* less than this in a frame is no step */
static const f32 PRESS_STICK = 0.3f;     /* less than this is no wish to move */
static const f32 OTHER_FLOOR = 125.0f; /* over a jump and a step. A point this far over or under a bot is not where it stands */
static const f32 ESCAPE_CLEARANCE = 100.0f;
static const f32 ESCAPE_DISTANCE = 200.0f;
static const f32 STALLED_LINK_COST = 51200.0f;

void Nav_ResetStall(AiController *controller) {
    controller->stallAnchor = (CVector3){0.0f, 0.0f, 0.0f};
    controller->stallEscapePoint = (CVector3){0.0f, 0.0f, 0.0f};
    controller->stallFrames = 0;
    controller->stallEscapeFrames = 0;
    controller->stallAvoidFrames = 0;
    controller->stallWaitFrames = 0;
    controller->stallAttempts = 0;
    controller->stalledFrom = -1;
    controller->stalledTo = -1;
    controller->stalled = 0;
    controller->lingerAnchor = (CVector3){0.0f, 0.0f, 0.0f};
    controller->pressPlace = (CVector3){0.0f, 0.0f, 0.0f};
    controller->lingerFrames = 0;
    controller->pressFrames = 0;
}

static f32 stallHeightTo(const SharedPlayer *player, s32 node) {
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, node);
    return fabsf(point->position.y - player->actor.position0.y);
}

static s32 stallIsWet(s32 node) {
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, node);
    return ((u32)navigation_point_flags(point) & (u32)POINT_IN_WATER) != 0U;
}

/* The nearest point in the water, or -1 for an arena without one. */
static s32 stallNearestWater(const SharedPlayer *player) {
    f32 least = 0.0f;
    s32 nearest = -1;
    s32 i;

    for (i = 0; i < g_navigationGraph.m_nNavNodes; i++) {
        const NavigationPoint *point = navigationRecord(g_navigationGraph.points, i);
        const f32 x = point->position.x - player->actor.position0.x;
        const f32 y = point->position.y - player->actor.position0.y;
        const f32 z = point->position.z - player->actor.position0.z;
        const f32 squared = x * x + y * y + z * z;
        if (!stallIsWet(i)) {
            continue;
        }
        if (nearest < 0 || squared < least) {
            nearest = i;
            least = squared;
        }
    }
    return nearest;
}

/* Whether a bot is on its way between two points: on a link of phases, on a ladder or in the air. */
static s32 stallIsBetween(const AiController *controller, const SharedPlayer *player) {
    const u32 motion = (u32)player->actor.motionState;

    if (controller->linkTraversalPhase != 0 || (motion & (u32)CLIMBS) != 0U || player->actionState == STATE_CLIMB) {
        return 1;
    }
    return (motion & ((u32)SWIMS | (u32)ON_GROUND)) == 0U;
}

/* Whether a point is on the floor a bot stands on, or on the water he swims in. */
static s32 stallIsAtLevel(const SharedPlayer *player, s32 node, s32 swims) {
    if (swims && stallIsWet(node)) {
        return 1;
    }
    return stallHeightTo(player, node) < OTHER_FLOOR;
}

/* Whether a bot may take another point as his own: he stands on its floor or swims to it, and nothing shuts the way. */
static s32 stallMayTake(const AiController *controller, SharedPlayer *player, s32 node, s32 swims) {
    if (node < 0 || node == controller->current) {
        return 0;
    }
    if (!swims && stallHeightTo(player, node) >= OTHER_FLOOR) {
        return 0;
    }
    return Portal_IsNodeMovementBlocked(&g_navigationGraph, player, node) != 0;
}

/* Whether a bot is on the slope that leads from a point to his own. Half way he takes the point at its other end, which may be
 * a floor over him or under him. He did not fall there, and his route still holds. */
static bool stallIsOnSlope(const AiController *controller, s32 node) {
    s32 link;

    if (node != controller->previous) {
        return false;
    }
    link = Portal_FindLinkIndex(&g_navigationGraph, node, controller->current);
    return link >= 0 && ((const NavigationPortal *)navigationRecord(g_navigationGraph.m_pusNavLinks, link))->kind == WALK_LINK;
}

/* The point of a bot is the nearest one of its links seen from above, so a bot that a fight pushed off a ledge keeps the
 * point over it and walks the way of the upper floor into a wall. One that swims far under a point on land takes itself to
 * be there and waits. A bot on a lift or in a jump is between two points, and the points of water lie on its surface, so a
 * swimmer deep under one of them is where he should be. */
void Nav_RejoinGraph(AiController *controller) {
    SharedPlayer *player = controller->player;
    const s32 swims = ((u32)player->actor.motionState & (u32)SWIMS) != 0U;
    s32 nearest;
    s32 i;

    if (controller->current < 0 || stallIsBetween(controller, player) || stallIsAtLevel(player, controller->current, swims)) {
        return;
    }
    nearest = swims ? stallNearestWater(player) : Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0);
    if (!swims && stallIsOnSlope(controller, nearest)) {
        return;
    }
    if (!stallMayTake(controller, player, nearest, swims)) {
        return;
    }
    controller->current = nearest;
    controller->previous = nearest;
    controller->routeGoal = -1;
    controller->previousPortalLink = -1;
    for (i = 0; i < 4; i++) {
        controller->queue[i] = -1;
    }
}

/* Whether the bot left the circle it was last seen to move in. Height counts only for a bot that climbs or swims, because
 * a hop on the spot changes nothing but the height. */
static s32 stallHasMoved(const AiController *controller, const SharedPlayer *player) {
    const f32 x = player->actor.position0.x - controller->stallAnchor.x;
    const f32 z = player->actor.position0.z - controller->stallAnchor.z;
    f32 squared = x * x + z * z;

    if (((u32)player->actor.motionState & (u32)CLIMB_OR_SWIM) != 0U || player->actionState == STATE_CLIMB) {
        const f32 y = player->actor.position0.y - controller->stallAnchor.y;
        squared += y * y;
    }
    return squared > PROGRESS_RADIUS * PROGRESS_RADIUS;
}

bool Nav_IsSideClear(AiController *controller, s32 sector) {
    SharedPlayer *player = controller->player;

    Wheel_MeasureWheelReach(player, sector);
    Wheel_MeasureWheelClearance(player, sector);
    return controller->reach[sector] >= ESCAPE_CLEARANCE && controller->clearance[sector] >= ESCAPE_CLEARANCE;
}

/* The angle over the ground from a player to a point. */
static f32 stallAngleTo(const SharedPlayer *player, const CVector3 *point) {
    return atan2f(point->x - player->actor.position0.x, point->z - player->actor.position0.z);
}

/* Picks the point to step to: the first of the sides and the back of the blocked way that has room and ground, starting
 * one side further on each attempt. With none of them clear it is the node the bot came from. */
static void stallPickEscape(AiController *controller, const SharedPlayer *player, f32 blockedAngle) {
    static const s32 turns[ESCAPE_TURNS] = {2, 6, 3, 5, 4};
    const CVector3 *position = &player->actor.position0;
    const s32 blocked = Wheel_GetDirectionSector(blockedAngle);
    s32 i;

    for (i = 0; i < ESCAPE_TURNS; i++) {
        const s32 sector = (blocked + turns[(controller->stallAttempts - 1 + i) % ESCAPE_TURNS]) % SECTORS;
        if (Nav_IsSideClear(controller, sector)) {
            controller->stallEscapePoint = *position;
            controller->stallEscapePoint.x += g_actorRadialDirections[sector].x * ESCAPE_DISTANCE;
            controller->stallEscapePoint.z += g_actorRadialDirections[sector].z * ESCAPE_DISTANCE;
            return;
        }
    }
    controller->stallEscapePoint = *position;
    if (controller->current >= 0 && controller->current < g_navigationGraph.m_nNavNodes) {
        const NavigationPoint *point = navigationRecord(g_navigationGraph.points, controller->current);
        controller->stallEscapePoint = point->position;
    }
}

/* Drops the route and its link, and sends the bot to the next point to step to. */
static void stallBeginEscape(AiController *controller, SharedPlayer *player) {
    controller->stalled = 1;
    controller->stallAttempts++;
    controller->stallFrames = 0;
    controller->stallEscapeFrames = ESCAPE_FRAMES;
    controller->stallAvoidFrames = AVOID_FRAMES;
    if (controller->queue[0] != -1) {
        controller->stalledTo = controller->queue[0];
        controller->stalledFrom =
            controller->current == controller->queue[0] ? controller->previous : controller->current;
    }
    stallPickEscape(controller, player, stallAngleTo(player, &controller->destination));
    Scaled_ClearNodeQueue(controller);
    controller->routeGoal = -1;
    controller->linkTraversalPhase = 0;
    controller->previousPortalLink = -1;
    if (controller->stallAttempts >= NEW_GOAL_ATTEMPT && controller->goal == controller->mode) {
        controller->goal = controller->current;
        controller->mode = controller->current;
    }
}

s32 Nav_SteerStallEscape(AiController *controller) {
    if (controller->stallEscapeFrames <= 0) {
        return 0;
    }
    controller->routeComplete = 0;
    controller->holdMovement = 0;
    controller->airPitchNode = 0;
    controller->jumpLinkActive = 0;
    controller->kindFourLinkActive = 0;
    controller->linkTraversalPhase = 0;
    controller->destination = controller->stallEscapePoint;
    return 1;
}

/* Whether standing still is right: the bot is at its goal, waits for a platform, is stunned or is dead. A wait ends after a
 * while, for a platform that never comes would hold the bot for the whole match. */
static s32 stallMayStand(AiController *controller, const SharedPlayer *player) {
    const bool atGoal = controller->mode == -1 || controller->mode == controller->current;
    if (controller->routeComplete != 0 && atGoal) {
        return 1;
    }
    if (controller->holdMovement != 0 && controller->jumpLinkActive == 0 && ++controller->stallWaitFrames < WAIT_FRAMES) {
        return 1;
    }
    return player->jumpCooldown > 0.0f || player->actionState == STATE_DEAD;
}

/* Whether the route holds a bot in one place, or lets it move so little over the ground that the wide circle says nothing. */
static bool stallIsHeld(const AiController *controller, const SharedPlayer *player) {
    if (controller->routeComplete != 0 || controller->holdMovement != 0 || controller->linkTraversalPhase != 0) {
        return true;
    }
    if (((u32)player->actor.motionState & (u32)CLIMB_OR_SWIM) != 0U || player->actionState == STATE_CLIMB) {
        return true;
    }
    return player->jumpCooldown > 0.0f || player->actionState == STATE_DEAD;
}

static void stallLeaveCircle(AiController *controller, const SharedPlayer *player) {
    controller->lingerAnchor = player->actor.position0;
    controller->lingerFrames = 0;
}

/* Counts the frames a bot of a crowd walks its route in the wide circle. One that rubs along a wall or is pushed to and fro at it
 * leaves the narrow circle again and again, and never this one. */
static bool stallLingers(AiController *controller, const SharedPlayer *player) {
    if (!Nav_IsCrowd()) {
        return false;
    }
    const f32 x = player->actor.position0.x - controller->lingerAnchor.x;
    const f32 z = player->actor.position0.z - controller->lingerAnchor.z;
    if (x * x + z * z > LINGER_RADIUS * LINGER_RADIUS || stallIsHeld(controller, player)) {
        stallLeaveCircle(controller, player);
        return false;
    }
    if (++controller->lingerFrames < LINGER_FRAMES) {
        return false;
    }
    stallLeaveCircle(controller, player);
    return true;
}

bool Nav_FightsInSight(const AiController *controller) {
    static const u32 states = 1U << (u32)BEHAVIOR_PURSUIT_STRAFE | 1U << (u32)BEHAVIOR_RANGED_COMBAT |
                              1U << (u32)BEHAVIOR_CLOSE_COMBAT | 1U << (u32)BEHAVIOR_VISIBLE_PURSUIT;

    if (controller->target == 0 || controller->visible == 0 || controller->state < 0) {
        return false;
    }
    return (states >> (u32)controller->state & 1U) != 0U;
}

/* Counts the frames in which a fighting bot held the stick and its body stood. Returns true once they are too many. */
static bool stallPresses(AiController *controller, const SharedPlayer *player, const CVector3 *before) {
    const CVector3 *now = &player->actor.position0;
    const bool stood = hypotf(now->x - before->x, now->z - before->z) < PRESS_STEP;

    if (stood && hypotf(player->liftInput, player->strafe) >= PRESS_STICK) {
        return ++controller->pressFrames >= PRESS_FRAMES;
    }
    controller->pressFrames -= PRESS_EASES;
    if (controller->pressFrames <= 0) {
        controller->pressFrames = 0;
        if (controller->stallAvoidFrames <= 0) {
            controller->stallAttempts = 0;
        }
    }
    return false;
}

/* Sends a fighting bot to a clear side of the way it pressed. It keeps its target and looks at it. */
static void stallLeaveWall(AiController *controller, SharedPlayer *player) {
    controller->pressFrames = 0;
    controller->stalled = 1;
    controller->stallAttempts++;
    controller->stallEscapeFrames = ESCAPE_FRAMES;
    controller->stallAnchor = player->actor.position0;
    stallPickEscape(controller, player, Nav_StepAngle(player));
}

void Nav_WatchFight(AiController *controller) {
    SharedPlayer *player = controller->player;
    const CVector3 before = controller->pressPlace;

    if (!Nav_IsCrowd()) {
        return;
    }
    controller->pressPlace = player->actor.position0;
    if (!Nav_FightsInSight(controller)) {
        controller->pressFrames = 0;
        return;
    }
    stallLeaveCircle(controller, player);
    if (stallIsBetween(controller, player)) {
        return;
    }
    if (controller->stallEscapeFrames > 0) {
        --controller->stallEscapeFrames;
        if (controller->stallEscapeFrames == 0 || stallHasMoved(controller, player)) {
            controller->stallEscapeFrames = 0;
            controller->stalled = 0;
            return;
        }
    } else if (stallPresses(controller, player, &before)) {
        stallLeaveWall(controller, player);
    } else {
        return;
    }
    Nav_StepToward(controller, &controller->stallEscapePoint);
}

void Nav_WatchRouteProgress(AiController *controller) {
    SharedPlayer *player = controller->player;
    const bool lingers = stallLingers(controller, player);

    if (controller->stallAvoidFrames > 0) {
        --controller->stallAvoidFrames;
        if (controller->stallAvoidFrames == 0) {
            controller->stallAttempts = 0;
        }
    }
    if (stallHasMoved(controller, player)) {
        controller->stallAnchor = player->actor.position0;
        controller->stallFrames = 0;
        controller->stallWaitFrames = 0;
        controller->stallEscapeFrames = 0;
        controller->stalled = 0;
        if (!lingers) {
            return;
        }
    }
    if (lingers) {
        stallBeginEscape(controller, player);
    } else if (!stallMayStand(controller, player)) {
        s32 begin;
        if (controller->stallEscapeFrames > 0) {
            begin = --controller->stallEscapeFrames == 0;
        } else {
            begin = ++controller->stallFrames >= STALL_FRAMES;
        }
        if (begin) {
            stallBeginEscape(controller, player);
        }
    }
    if (controller->stalled != 0) {
        player->actionFlags = (s32)((u32)player->actionFlags & ~(u32)PRESS_JUMP);
        if (controller->stallAttempts >= JUMP_ATTEMPT && controller->stallEscapeFrames == ESCAPE_FRAMES) {
            player->actionFlags = (s32)((u32)player->actionFlags | (u32)PRESS_JUMP);
        }
    }
}

void Nav_AddStalledLinkCost(const AiController *controller) {
    NavigationSearchNode *node;

    if (controller->stallAvoidFrames <= 0) {
        return;
    }
    node = Portal_FindSearchNode(&g_navigationGraph, controller->stalledFrom);
    if (node != 0) {
        node->avoidKey = controller->stalledTo;
        node->avoidCost = STALLED_LINK_COST;
    }
}
