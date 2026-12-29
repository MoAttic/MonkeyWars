#include "AI/SOURCE.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/SELF.H"
#include "AI/NAV/JUMPROUTE.H"
#include "include_asm.h"

/* 80212C90_10.CPP */
void Nav_InitTimedJumpRoute(SharedPlayer *player) {
    AiController *inner;

    inner = player->aiController;
#line 18
    inner->handlerIndex = 0;
    Scaled_ResetBehaviorState(inner);
    inner->jumpTimer = -1;
    inner->behaviorResetFlag = 0;
}

extern void Scaled_SetBehaviourState(void *controller, s32 behaviourId);
extern void Nav_RunBehaviorHandler(void *aiController);
extern f32 Scaled_DistanceToNode(void *controller, s32 nodeId);
extern void Nav_SteerAlongRoute(void *);
extern void Nav_UpdatePlayerSteering(void *controller);

void Nav_UpdateTransientJumpRoute(SharedPlayer *player)
{
    void *state;
    s32 random;
    s32 actor_state;
    u32 flags;

    state = player->aiController;
#line 38
    if (!G_IsMonkey(((SharedPlayer *)(((AiController *)state)->player))->record)) {
#line 39
        Scaled_SetBehaviourState(state, 2);
        return;
    }

    Nav_RunBehaviorHandler(state);
    if (--((AiController *)state)->jumpTimer == 0) {
        actor_state = ((SharedPlayer *)(((AiController *)state)->player))->actionState;
#line 46
        flags = ((SharedPlayer *)(((AiController *)state)->player))->actor.motionState;
#line 47
        flags = (flags & 0x3000U) != 0;
        if (actor_state != 15 && !flags) {
            SharedPlayer *jumper = ((AiController *)state)->player;
            jumper->actionFlags = (s32)((u32)jumper->actionFlags | 0x10U);
#line 51
        }
    }

    if (((AiController *)state)->jumpTimer < 0) {
        random = Graphu64_NextRandom();
        ((AiController *)state)->jumpTimer = ((random % 5) + 3) * 15;
    }

    if (((AiController *)state)->mode != -1 &&
        Scaled_DistanceToNode(state, ((AiController *)state)->mode) < g_timedJumpRouteArrivalDistance) {
        SharedPlayer *jumper = ((AiController *)state)->player;
        jumper->actionFlags = (s32)((u32)jumper->actionFlags | 0x10U);
#line 61
    }
    Nav_SteerAlongRoute(state);
    Nav_UpdatePlayerSteering(state);
}

/* 800C6E84_21.CPP */
/* ROM-grounded data: src/g_Nav_UpdateTransientJumpRouteConstantWords_Jumproute.c */
const float g_Nav_UpdateTransientJumpRouteConstantWords[1] = {
    102.399994f,
};



