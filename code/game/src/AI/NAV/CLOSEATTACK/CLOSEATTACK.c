#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/BRAIN.H"


#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU)
unsigned int k_CloseattackEncodedWords[3] = {
    0x00804021, 0x00854821, 0x0109082B,
};
#endif
#if defined(VERSION_EU_X)
unsigned int k_CloseattackEncodedWords[3] = {
    0x3FE52EDF, 0x3F800000, 0x3FE52EDF,
};
#endif
#endif

/* Route-following check for a computer driver's brain: when it has a target at 0x64, it calls UpdateCloseAttack if Nav_CheckTarget_de reports the target reached, and again when its route node at 0xC (unless -1) lies closer than 100 to the position Scaled_GetControllerPosition gives; always returns one. */


extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, char [])

extern s32 Scaled_HasLineOfSight(Brain *, void *);
extern void UpdateCloseAttack(Brain *brainAddress);
extern void *Scaled_GetControllerPosition(Brain *controller);
extern void *Portal_GetGraphPoint(char *, s32);
extern f32 Graphu64_GetPointDistance(void *, void *);

s32 Nav_CheckCloseAttackRoute(Brain *brain) {
    void *pos;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(brain->target)== 0) {
#else
#line 33
    if (brain->target == 0) {
#endif
#line 34
        return 1;
    }
#if __SIZEOF_POINTER__ > 4
    if (Scaled_HasLineOfSight(brain, GUEST_GET(brain->target, void *)) != 0) {
#else
#line 36
    if (Scaled_HasLineOfSight(brain, brain->target) != 0) {
#endif
#line 37
        UpdateCloseAttack(brain);
    }
    if (brain->destination == -1) {
        return 1;
    }
    pos = Scaled_GetControllerPosition(brain);
    if (Graphu64_GetPointDistance(pos, Portal_GetGraphPoint(g_navigationGraph, brain->destination)) < 100.0f) {
        UpdateCloseAttack(brain);
    }
    return 1;
}
