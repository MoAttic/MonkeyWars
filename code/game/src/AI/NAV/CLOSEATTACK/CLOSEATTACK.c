#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"



/* Route-following check for a computer driver's brain: when it has a target at 0x64, it calls UpdateCloseAttack if Nav_CheckTarget_de reports the target reached, and again when its route node at 0xC (unless -1) lies closer than 100 to the position Scaled_GetControllerPosition gives; always returns one. */



extern s32 Scaled_HasLineOfSight(AiController *, void *);
extern void UpdateCloseAttack(AiController *brainAddress);
extern void *Scaled_GetControllerPosition(AiController *controller);
extern void *Portal_GetGraphPoint(char *, s32);
extern f32 Graphu64_GetPointDistance(void *, void *);

s32 Nav_CheckCloseAttackRoute(AiController *brain) {
    void *pos;

    if (((uintptr_t)(brain->target))== 0) {
#line 34
        return 1;
    }
    if (Scaled_HasLineOfSight(brain, ((void *)(brain->target))) != 0) {
#line 37
        UpdateCloseAttack(brain);
    }
    if (brain->mode == -1) {
        return 1;
    }
    pos = Scaled_GetControllerPosition(brain);
    if (Graphu64_GetPointDistance(pos, Portal_GetGraphPoint(&g_navigationGraph, brain->mode)) < 100.0f) {
        UpdateCloseAttack(brain);
    }
    return 1;
}
