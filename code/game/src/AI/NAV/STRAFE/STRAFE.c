#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/MANEUVER.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"
#include "AI/NAV/STRAFE/STRAFE.H"

extern void Nav_RunBehaviorHandler(AiController *aiController);
extern s32 Scaled_SetBehaviourState(AiController *controller, s32 state);

/* Chases a target and dodges on the way. A bot that loses sight of it follows by the route, and one that no route leads to
 * its target goes back to following. */
void Nav_UpdatePursuitStrafe(SharedPlayer *actor) {
    AiController *brain = ((SharedPlayer *)actor->actor.behavior.animation)->aiController;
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
    if (brain->visible == 0) {
        Nav_FollowLostTarget(brain, node);
    } else if (Nav_PressPursuit(brain, target, BEHAVIOR_PURSUIT_STRAFE)) {
        return;
    }
    if (Nav_LostRouteToTarget(brain, node)) {
        Scaled_SetBehaviourState(brain, BEHAVIOR_FOLLOW_TARGET);
    }
}
