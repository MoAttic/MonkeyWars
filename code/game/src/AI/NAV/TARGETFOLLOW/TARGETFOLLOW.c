#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "AI/SOURCE.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "AI/NAV/TARGETFOLLOW.H"
#include "include_asm.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"

/* 80212C90_3.CPP */
void Nav_InitTargetFollowing(struct TargetFollowingActorView *actor) {
    AiController *brain = ((SharedPlayer *)actor)->aiController;
#line 14

    brain->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    brain->behaviorResetFlag = 0;
}


extern void Nav_RunBehaviorHandler(void *);
extern void Nav_SteerAlongRoute(void *);
extern void Nav_UpdatePlayerSteering(void *controller);

void Nav_UpdateTargetRouteFollow(void *actorObject)
{
    AiTarget *actor = actorObject;
    AiController *state;
    AiTarget *peer;
    AiController *peer_state;
    s32 value;

    state = ((SharedPlayer *)actor)->aiController;
#line 47
    peer = ((AiTarget *)(state->target));
#line 48
    if (peer == 0) {
        Nav_RunBehaviorHandler(state);
        return;
    }
    peer_state = ((SharedPlayer *)peer)->aiController;
#line 53
    value = peer_state->current;
    if (value != state->fallback) {
        state->fallback = value;
    }
    Nav_SteerAlongRoute(state);
    Nav_RunBehaviorHandler(state);
    Nav_UpdatePlayerSteering(state);
}



/* 80212C90_4.CPP */

