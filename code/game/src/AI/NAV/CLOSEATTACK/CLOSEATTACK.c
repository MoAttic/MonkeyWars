#include "AI/NAV/SIGHT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "TYPES.H"
#include "AI/NAV/CLOSEATTACK/CLOSEATTACK.H"

extern void UpdateCloseAttack(AiController *brainAddress);
extern void *Scaled_GetControllerPosition(AiController *controller);
extern void *Portal_GetGraphPoint(char *, s32);
extern f32 Graphu64_GetPointDistance(void *, void *);

enum { NO_NODE = -1 };

/* How near a bot comes to the node it walks to before it picks an attack again. */
static const f32 NODE_REACH = 100.0f;

/* Picks an attack for a bot that sees its target, and again as it arrives at the node it walks to. Always returns 1. */
s32 Nav_CheckCloseAttackRoute(AiController *brain) {
    if (brain->target == 0) {
        return 1;
    }
    if (Nav_CanSeeTarget(brain, brain->target)) {
        UpdateCloseAttack(brain);
    }
    if (brain->mode == NO_NODE) {
        return 1;
    }
    void *position = Scaled_GetControllerPosition(brain);
    if (Graphu64_GetPointDistance(position, Portal_GetGraphPoint((char *)&g_navigationGraph, brain->mode)) < NODE_REACH) {
        UpdateCloseAttack(brain);
    }
    return 1;
}
