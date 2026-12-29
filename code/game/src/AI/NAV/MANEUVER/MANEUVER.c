/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steps the fighting behaviors of a bot share. Each one rolls its random numbers in a fixed order, so a match replays. */
#include "AI/NAV/MANEUVER.H"
#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/SIGHT.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"
#include "qcommon/com_rng.h"

extern CNavData g_navigationGraph;
extern s32 Graphu64_NextRandom(void);
extern f32 Graphu64_GetSquaredDistance(CVector3 *from, CVector3 *to);
extern s32 Scaled_SetBehaviourState(AiController *controller, s32 state);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *controller);
extern f32 Scaled_UpdateDifficultyAimJitter(void *controller);
extern f32 Nav_SteerTowardPoint(AiController *brain, CVector3 *target, f32 rate, f32 offset);
extern s32 Wheel_GetDirectionSector(f32 angle);
extern void Wheel_MeasureWheelClearance(SharedPlayer *player, s32 wheel);
extern s32 Route_GetRouteRelation(void *table, s32 from, s32 to);
extern void Nav_SteerAlongRoute(AiController *controller);
extern void Nav_UpdatePlayerSteering(AiController *controller);
extern void Portal_DispatchActorBehavior(void *controller);

enum {
    CLIMB_OR_SWIM = 0x3000,
    SIGHT_FRAMES = 4, /* think frames from one look to the next */
    PROBE_TURNS = 2,  /* half of the bots measure the ground each step */
    PATTERN_LEFT = 0,
    PATTERN_RIGHT = 1,
    PATTERN_STILL = 2,
    PATTERN_FRAMES = 12, /* the shortest dodge */
    PATTERN_SPREAD = 4,
    NO_NODE = -1
};

static const f32 HALF_TURN = 3.1415927f;
static const f32 QUARTER_TURN = 1.5707964f;
static const f32 ROOM_TO_WALK = 100.0f;
static const f32 TURN_RATE = 2.0f;
static const f32 PURSUIT_PACE = 0.4f;
static const f32 RETREAT_SQUARED_DISTANCE = 600.0f * 600.0f;

/**
 * Gives the player a bot fights.
 *
 * @param brain The bot, with a target.
 * @return The player.
 */
SharedPlayer *Nav_CombatTarget(const AiController *brain) {
    return ((SharedPlayer *)brain->target)->actor.behavior.animation;
}

/**
 * Looks for the target every fourth think frame.
 *
 * @param brain The bot, with a target.
 */
void Nav_PollTargetSight(AiController *brain) {
    if ((u32)brain->frames % SIGHT_FRAMES == 0U) {
        brain->visible = Nav_CanSeeTarget(brain, brain->target);
    }
    brain->frames += 1;
}

/**
 * Tells whether a player is on a climb wall or in water.
 *
 * @param player The player.
 * @return 1 when it is.
 */
static s32 climbsOrSwims(const SharedPlayer *player) {
    return ((u32)player->actor.motionState & (u32)CLIMB_OR_SWIM) != 0U;
}

/**
 * Sends a bot that climbs or swims to open ground when its target does neither.
 *
 * @param brain The bot.
 * @param target The player it fights.
 * @return 1 when the bot leaves the fight.
 */
s32 Nav_LeaveWaterOrWall(AiController *brain, const SharedPlayer *target) {
    if (!climbsOrSwims(brain->player) || climbsOrSwims(target)) {
        return 0;
    }
    Scaled_SetBehaviourState(brain, BEHAVIOR_SEEK_OPEN_GROUND);
    return 1;
}

/**
 * Tells whether a bot can walk toward an angle.
 *
 * @param brain The bot.
 * @param angle The angle in radians.
 * @return 1 with room to walk.
 */
s32 Nav_HasRoomToward(AiController *brain, f32 angle) {
    SharedPlayer *player = brain->player;
    const s32 sector = Wheel_GetDirectionSector(angle);
    if (((u64)player->playerIndex + Com_RngSharedStep()) % PROBE_TURNS == 0U) {
        Wheel_MeasureWheelClearance(player, sector);
    }
    return !(brain->clearance[sector] < ROOM_TO_WALK);
}

/**
 * Dodges to the side of the bot's pattern, or stops where that side has no room.
 *
 * @param brain The bot.
 * @param speed The dodge, as a share of the full stick.
 */
void Nav_StrafeByPattern(AiController *brain, f32 speed) {
    SharedPlayer *player = brain->player;
    const f32 ahead = player->actor.yaw - HALF_TURN;
    f32 side;
    f32 strafe;

    if (brain->pattern == PATTERN_LEFT) {
        side = ahead - QUARTER_TURN;
        strafe = -speed;
    } else if (brain->pattern == PATTERN_RIGHT) {
        side = ahead + QUARTER_TURN;
        strafe = speed;
    } else {
        player->strafe = 0.0f;
        return;
    }
    if (!Nav_HasRoomToward(brain, side)) {
        brain->pattern = PATTERN_STILL;
        strafe = 0.0f;
    }
    player->strafe = strafe;
}

/**
 * Walks the route to a target the bot lost sight of.
 *
 * @param brain The bot.
 * @param node The node the target was last at.
 */
void Nav_FollowLostTarget(AiController *brain, s32 node) {
    brain->mode = node;
    Nav_SteerAlongRoute(brain);
    Nav_UpdatePlayerSteering(brain);
}

/**
 * Takes note of the node a target moved to.
 *
 * @param brain The bot.
 * @param node The node the target is at.
 * @return 1 when it moved to a node no route leads to.
 */
s32 Nav_LostRouteToTarget(AiController *brain, s32 node) {
    if (node == brain->fallback) {
        return 0;
    }
    brain->fallback = node;
    return Route_GetRouteRelation(&g_navigationGraph, brain->current, node) == 0;
}

/**
 * Rolls the next dodge of a pursuit. Half of them stand still.
 *
 * @param brain The bot.
 */
static void rollPursuitPattern(AiController *brain) {
    brain->timer = Graphu64_NextRandom() % PATTERN_SPREAD + PATTERN_FRAMES;
    brain->pattern = Graphu64_NextRandom() % PATTERN_STILL;
    if (Graphu64_NextRandom() % 2 == 1) {
        brain->pattern = PATTERN_STILL;
    }
}

/**
 * Runs one frame of a pursuit of a target in sight.
 *
 * @param brain The bot.
 * @param target The player it chases.
 * @param retreat The combat step the bot keeps when it backs off.
 * @return 1 when the bot backs off.
 */
s32 Nav_PressPursuit(AiController *brain, SharedPlayer *target, s32 retreat) {
    SharedPlayer *player = brain->player;
    CVector3 *aim = &target->actor.position0;

    if (Graphu64_GetSquaredDistance(aim, &player->actor.position0) < RETREAT_SQUARED_DISTANCE) {
        brain->combat = retreat;
        Scaled_SetBehaviourState(brain, BEHAVIOR_RETREAT);
        return 1;
    }
    const f32 speed = Scaled_ScaleCharacterSettingByDifficulty(brain) * PURSUIT_PACE;
    if (--brain->timer <= 0) {
        rollPursuitPattern(brain);
    }
    Nav_SteerTowardPoint(brain, aim, TURN_RATE, Scaled_UpdateDifficultyAimJitter(brain));
    Nav_StrafeByPattern(brain, speed);
    brain->queue[0] = NO_NODE;
    Portal_DispatchActorBehavior(brain);
    return 0;
}
