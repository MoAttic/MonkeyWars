#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/MANEUVER.H"
#include "AI/NAV/NAV_INITPURSUITSTRAFE.H"
#include "AI/NAV/NAV_UPDATECLOSECOMBAT.H"
#include "AI/NAV/NAV_UPDATERANGEDCOMBAT.H"
#include "AI/NAV/NAV_UPDATEVISIBLEPURSUIT.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"

#include <math.h>

/* How a bot fights a target it sees: it keeps the distance it rolled, dodges, hops and works its weapon. */

extern CNavData g_navigationGraph;
extern s32 Graphu64_NextRandom(void);
extern f32 Graphu64_GetSquaredDistance(CVector3 *from, CVector3 *to);
extern void Nav_RunBehaviorHandler(void *aiController);
extern s32 Nav_SelectPlayerState(AiController *controller);
extern f32 Nav_SteerTowardPoint(AiController *brain, CVector3 *target, f32 rate, f32 offset);
extern void *Portal_GetGraphPoint(void *table, s32 index);
extern void Portal_DispatchActorBehavior(void *controller);
extern s32 Scaled_SetBehaviourState(AiController *controller, s32 state);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *controller);
extern f32 Scaled_UpdateDifficultyAimJitter(void *controller);

enum {
    ACTION_JUMP = 0x10,
    NODE_NO_COMBAT = 0x400, /* a bot does not follow its target there */
    NO_NODE = -1,
    PERCENT = 100,
    SIDES = 2,
    PATTERN_SPREAD = 4,
    PURSUIT_FRAMES = 12,
    HOP_WAITS = 2, /* a hop is at least this many waits apart */
    HOP_WAIT_FRAMES = 15
};

static const f32 HALF_TURN = 3.1415927f;
static const f32 TURN_RATE = 2.0f;
static const f32 DISTANCE_SLACK = 10000.0f; /* squared, as every chase distance */

/* The numbers that tell one way to fight from another. Distances are squared. */
typedef struct FightStyle {
    s32 patternFrames;  /* the shortest dodge */
    s32 distanceSpread; /* the distance to keep is rolled from distanceBase up to this much more */
    s32 distanceBase;
    s32 hopSpread; /* extra waits between two hops */
    f32 pace;      /* share of the character's speed it dodges with */
    f32 reach;     /* past this the bot walks to its target again */
} FightStyle;

static const FightStyle RANGED = {.patternFrames = 12,
                                  .distanceSpread = 250000,
                                  .distanceBase = 360000,
                                  .hopSpread = 2,
                                  .pace = 0.6f,
                                  .reach = INFINITY};
static const FightStyle CLOSE = {.patternFrames = 2,
                                 .distanceSpread = 32400,
                                 .distanceBase = 10000,
                                 .hopSpread = 1,
                                 .pace = 1.0f,
                                 .reach = 377487.3f};

static AiController *brainOf(const SharedPlayer *actor) {
    return ((SharedPlayer *)actor->actor.behavior.animation)->aiController;
}

/* Drops a target that stands where bots do not fight. */
static s32 leaveSafeNode(AiController *brain, s32 node) {
    if (((u32)navigation_point_flags(Portal_GetGraphPoint(&g_navigationGraph, node)) & (u32)NODE_NO_COMBAT) == 0U) {
        return 0;
    }
    brain->target = 0;
    Nav_SelectPlayerState(brain);
    return 1;
}

static void rollFight(AiController *brain, const FightStyle *style) {
    brain->timer = Graphu64_NextRandom() % PATTERN_SPREAD + style->patternFrames;
    brain->pattern = Graphu64_NextRandom() % SIDES;
    brain->distance2E0 = Graphu64_NextRandom() % style->distanceSpread + style->distanceBase;
}

/* Closes in on a target past the rolled distance, backs off from one inside it, and stands where there is no room. */
static void keepDistance(AiController *brain, f32 squaredDistance) {
    SharedPlayer *player = brain->player;
    const f32 wanted = (f32)brain->distance2E0;
    f32 lift = 0.0f;

    if (wanted < squaredDistance + DISTANCE_SLACK) {
        if (Nav_HasRoomToward(brain, player->actor.yaw - HALF_TURN)) {
            lift = 1.0f;
        }
    } else if (fabsf(squaredDistance - DISTANCE_SLACK) < wanted) {
        if (Nav_HasRoomToward(brain, player->actor.yaw)) {
            lift = -1.0f;
        }
    }
    player->liftInput = lift;
}

/* Hops now and then, more often for a faster character. */
static void hop(AiController *brain, const FightStyle *style, s32 chance) {
    SharedPlayer *player = brain->player;
    brain->jumpTimer -= 1;
    if (brain->jumpTimer == 0 && Graphu64_NextRandom() % PERCENT < chance) {
        player->actionFlags = (s32)((u32)player->actionFlags | (u32)ACTION_JUMP);
    }
    if (brain->jumpTimer < 0) {
        brain->jumpTimer = (Graphu64_NextRandom() % style->hopSpread + HOP_WAITS) * HOP_WAIT_FRAMES;
    }
}

/* One frame of the fight against a target in sight. Returns 1 when the target got out of reach. */
static s32 fightInSight(AiController *brain, SharedPlayer *target, const FightStyle *style) {
    CVector3 *aim = &target->actor.position0;
    const f32 speed = Scaled_ScaleCharacterSettingByDifficulty(brain);

    brain->timer -= 1;
    if (brain->timer <= 0) {
        rollFight(brain, style);
    }
    Nav_SteerTowardPoint(brain, aim, TURN_RATE, Scaled_UpdateDifficultyAimJitter(brain));
    const f32 squaredDistance = Graphu64_GetSquaredDistance(aim, &((SharedPlayer *)brain->player)->actor.position0);
    if (squaredDistance > style->reach) {
        brain->combat = BEHAVIOR_CLOSE_COMBAT;
        Scaled_SetBehaviourState(brain, BEHAVIOR_APPROACH);
        return 1;
    }
    keepDistance(brain, squaredDistance);
    Nav_StrafeByPattern(brain, speed * style->pace);
    brain->queue[0] = NO_NODE;
    hop(brain, style, (s32)speed);
    Portal_DispatchActorBehavior(brain);
    return 0;
}

static void fight(SharedPlayer *actor, const FightStyle *style) {
    AiController *brain = brainOf(actor);
    Nav_RunBehaviorHandler(brain);
    if (brain->target == 0) {
        return;
    }
    Nav_PollTargetSight(brain);
    SharedPlayer *target = Nav_CombatTarget(brain);
    if (Nav_LeaveWaterOrWall(brain, target)) {
        return;
    }
    const s32 node = ((AiController *)target->aiController)->current;
    if (leaveSafeNode(brain, node)) {
        return;
    }
    if (brain->visible == 0) {
        Nav_FollowLostTarget(brain, node);
    } else if (fightInSight(brain, target, style)) {
        return;
    }
    if (Nav_LostRouteToTarget(brain, node)) {
        Scaled_SetBehaviourState(brain, BEHAVIOR_FOLLOW_TARGET);
    }
}

void Nav_UpdateRangedCombat(SharedPlayer *actor) {
    fight(actor, &RANGED);
}

void Nav_UpdateCloseCombat(SharedPlayer *actor) {
    fight(actor, &CLOSE);
}

static void giveUpPursuit(AiController *brain) {
    brain->target = 0;
    Scaled_SetBehaviourState(brain, BEHAVIOR_ROAM);
}

/* Chases a target for as long as the bot sees it, and roams again once it does not or no route leads to it. */
void Nav_UpdateVisiblePursuit(SharedPlayer *actor) {
    AiController *brain = brainOf(actor);
    Nav_RunBehaviorHandler(brain);
    if (brain->target == 0) {
        giveUpPursuit(brain);
        return;
    }
    Nav_PollTargetSight(brain);
    SharedPlayer *target = Nav_CombatTarget(brain);
    if (Nav_LeaveWaterOrWall(brain, target)) {
        return;
    }
    const s32 node = ((AiController *)target->aiController)->current;
    if (brain->visible == 0) {
        giveUpPursuit(brain);
    } else if (Nav_PressPursuit(brain, target, BEHAVIOR_VISIBLE_PURSUIT)) {
        return;
    }
    if (Nav_LostRouteToTarget(brain, node)) {
        giveUpPursuit(brain);
    }
}

void Nav_InitPursuitStrafe(SharedPlayer *actor) {
    AiController *brain = brainOf(actor);
    brain->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % PATTERN_SPREAD + PURSUIT_FRAMES;
    brain->pattern = Graphu64_NextRandom() % SIDES;
}
