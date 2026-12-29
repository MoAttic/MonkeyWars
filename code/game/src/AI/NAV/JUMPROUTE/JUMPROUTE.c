#include "AI/SOURCE.H"
#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/JUMPROUTE.H"
#include "AI/NAV/ROAM.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELF.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/MATCH_ROLES.H"
#include "TYPES.H"
#include "include_asm.h"

/* How the monkey of Frag Tag flees: to a platform that frees it, with a hop now and then, and onto the platform with a jump. */

extern CNavData g_navigationGraph;
extern void Scaled_SetBehaviourState(void *controller, s32 behaviourId);
extern void Nav_RunBehaviorHandler(void *aiController);
extern f32 Scaled_DistanceToNode(void *controller, s32 nodeId);
extern void Nav_SteerAlongRoute(void *);
extern void Nav_UpdatePlayerSteering(void *controller);
extern void *Portal_FindSearchNode(void *graph, s32 key);

enum {
    ACTION_JUMP = 0x10,
    CLIMB_OR_SWIM = 0x3000,
    STATE_CLIMB = 15,
    POINT_HAS_OBJECT = 1,
    TAG_PLATFORM = 1614,
    HOP_WAITS = 3,
    HOP_SPREAD = 5,
    HOP_WAIT_FRAMES = 15
};

/* 80212C90_10.CPP */
void Nav_InitTimedJumpRoute(SharedPlayer *player) {
    AiController *brain = player->aiController;

    brain->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    brain->jumpTimer = -1;
    brain->behaviorResetFlag = 0;
}

static void pressJump(SharedPlayer *player) {
    player->actionFlags = (s32)((u32)player->actionFlags | (u32)ACTION_JUMP);
}

/* Hops now and then on the way, but not on a ladder or in the water. */
static void hopOnTheWay(AiController *brain) {
    SharedPlayer *player = brain->player;

    brain->jumpTimer -= 1;
    if (brain->jumpTimer == 0 && player->actionState != STATE_CLIMB &&
        ((u32)player->actor.motionState & (u32)CLIMB_OR_SWIM) == 0U) {
        pressJump(player);
    }
    if (brain->jumpTimer < 0) {
        brain->jumpTimer = (Graphu64_NextRandom() % HOP_SPREAD + HOP_WAITS) * HOP_WAIT_FRAMES;
    }
}

/* Whether the goal is a platform that still waits for the monkey. */
static bool goalIsPlatform(const AiController *brain) {
    if (brain->mode < 0 || brain->mode >= g_navigationGraph.m_nNavNodes) {
        return false;
    }
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, brain->mode);
    if (((u32)navigation_point_flags(point) & (u32)POINT_HAS_OBJECT) == 0U ||
        navigation_point_object_id(point) != TAG_PLATFORM) {
        return false;
    }
    const NavigationSearchNode *node = Portal_FindSearchNode(&g_navigationGraph, brain->mode);
    const LevelActor *platform = node != 0 ? node->object : 0;
    return platform != 0 && platform->behavior.state == 0;
}

/* The arenas of the cartridge that list Frag Tag have platforms. On any other arena, and once each platform is used, the goal is
 * whatever point the bot roamed to last. The jump onto a platform would then make it hop on that point for the rest of the match,
 * so it goes on fleeing from point to point. */
static void fleeOnward(AiController *brain) {
    if (brain->mode < 0 || brain->mode >= g_navigationGraph.m_nNavNodes || brain->mode == brain->current) {
        Nav_ChooseNewRoamingGoal(brain);
    }
}

void Nav_UpdateTransientJumpRoute(SharedPlayer *player) {
    AiController *brain = player->aiController;

    if (!G_IsMonkey(((SharedPlayer *)brain->player)->record)) {
        Scaled_SetBehaviourState(brain, BEHAVIOR_ROAM);
        return;
    }
    Nav_RunBehaviorHandler(brain);
    hopOnTheWay(brain);
    if (!goalIsPlatform(brain)) {
        fleeOnward(brain);
    } else if (Scaled_DistanceToNode(brain, brain->mode) < g_timedJumpRouteArrivalDistance) {
        pressJump(brain->player);
    }
    Nav_SteerAlongRoute(brain);
    Nav_UpdatePlayerSteering(brain);
}

/* 800C6E84_21.CPP */
/* ROM-grounded data: src/g_Nav_UpdateTransientJumpRouteConstantWords_Jumproute.c */
const float g_Nav_UpdateTransientJumpRouteConstantWords[1] = {
    102.399994f,
};
