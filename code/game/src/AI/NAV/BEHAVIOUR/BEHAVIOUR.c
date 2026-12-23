#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELF.H"
#include "TYPES.H"
#include "include_asm.h"

struct Selection;
extern int Nav_AdvancePickupRouteSelection(struct Selection *);
static int runAdvancePickupRouteSelection(void *controller) { return Nav_AdvancePickupRouteSelection(controller); }
extern int Nav_CheckCloseAttackRoute(AiController *);
static int runCheckCloseAttackRoute(void *controller) { return Nav_CheckCloseAttackRoute(controller); }
struct Chaser;
extern int Nav_CollectEnemyTargets(struct Chaser *);
static int runCollectEnemyTargets(void *controller) { return Nav_CollectEnemyTargets(controller); }
extern int Nav_RebuildRequestedGoalRoute(void *);
extern int Nav_RefineBallisticAim(AiController *);
static int runRefineBallisticAim(void *controller) { return Nav_RefineBallisticAim(controller); }
extern int Nav_SelectChaseObjectGoal(void *);
static int runSelectCloseAttackPickupGoal(void *controller) { return Nav_SelectCloseAttackPickupGoal(controller); }
struct PickupGoalControllerView;
extern int Nav_SelectPickupGoal(struct PickupGoalControllerView *);
static int runSelectPickupGoal(void *controller) { return Nav_SelectPickupGoal(controller); }
struct AiController;
extern int Nav_SelectPlayerState(struct AiController *);
static int runSelectPlayerState(void *controller) { return Nav_SelectPlayerState(controller); }
extern int Nav_SelectSecondAmmoGroupVariantOne(void *);
extern int Nav_SelectSecondAmmoGroupVariantTwo(void *);
static int runSelectStationaryObjectGoal(void *controller) { return Nav_SelectStationaryObjectGoal(controller); }
extern int Nav_SelectWeaponFromFirstAmmoGroup(void *);
extern int Nav_SelectWeaponFromSecondAmmoGroup(void *);
extern int Nav_SelectWeaponFromThirdAmmoGroup(void *);
struct AiController;
extern int Nav_UpdateRouteIntermediateGoal(struct AiController *);
static int runUpdateRouteIntermediateGoal(void *controller) { return Nav_UpdateRouteIntermediateGoal(controller); }
extern int Target_UpdateTargetSelection(void *);
extern int UpdateCloseAttack(void *);

typedef int (*Handler)(void *);
static Handler const characterHandlers[14][20] = {
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, runSelectPlayerState},
    {runUpdateRouteIntermediateGoal, Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, runCheckCloseAttackRoute, runRefineBallisticAim, runSelectPlayerState},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, runSelectPlayerState},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, UpdateCloseAttack, runAdvancePickupRouteSelection, Nav_SelectWeaponFromThirdAmmoGroup, runRefineBallisticAim, runSelectPlayerState},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, UpdateCloseAttack, runAdvancePickupRouteSelection, Nav_SelectWeaponFromSecondAmmoGroup, runRefineBallisticAim, runSelectPlayerState},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, UpdateCloseAttack, Nav_SelectWeaponFromFirstAmmoGroup, runRefineBallisticAim, runSelectPlayerState},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, Nav_SelectSecondAmmoGroupVariantOne, runRefineBallisticAim, runSelectPlayerState},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, Nav_SelectSecondAmmoGroupVariantTwo, runRefineBallisticAim, runSelectPlayerState},
    {runSelectPickupGoal, Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, Nav_SelectSecondAmmoGroupVariantTwo, runRefineBallisticAim, runSelectPlayerState},
    {runSelectCloseAttackPickupGoal, Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, runSelectPlayerState, Nav_SelectWeaponFromSecondAmmoGroup, runRefineBallisticAim},
    {Nav_SelectChaseObjectGoal, Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, Nav_SelectWeaponFromSecondAmmoGroup, runRefineBallisticAim},
    {runSelectStationaryObjectGoal, Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets},
    {Nav_RebuildRequestedGoalRoute},
    {Nav_RebuildRequestedGoalRoute, runCollectEnemyTargets, Target_UpdateTargetSelection, Nav_SelectWeaponFromThirdAmmoGroup, runRefineBallisticAim, runSelectPlayerState},
};

void Nav_RunBehaviorHandler(void *aiController) {
    s32 origIdx;
    s32 idx;
    s32 idx2;
    Handler fn;
    s32 result;

    origIdx = ((AiController *)aiController)->state;
    if ((u32)origIdx >= 14) {
        ((AiController *)aiController)->state = 0;
    }
    idx = ((AiController *)aiController)->state;
    {
        Handler const *gtable = characterHandlers[idx];
        if (gtable != 0) {
            idx2 = ((AiController *)aiController)->handlerIndex;
            fn = gtable[idx2];
            if (fn == 0) {
                ((AiController *)aiController)->handlerIndex = 0;
                fn = gtable[0];
            }
            if (fn != 0) {
                result = fn(aiController);
                if (result != 0) {
                    ((AiController *)aiController)->handlerIndex = ((AiController *)aiController)->handlerIndex + 1;
                }
                if (((AiController *)aiController)->state != origIdx) {
                    ((AiController *)aiController)->handlerIndex = 0;
                }
            }
        }
    }
}

/* Resets a player's eight pairs of levels at offsets 0x1D0 and 0x1F0 to g_behaviorInitialPlayerDistance, clears the word
   at 0x1CC, sets 0x288 and loads 0x210 with g_behaviorInitialPlayerLevel, when the player exists and is active. */





void Nav_ResetWheelProbeState(AiController *player) {
    u32 i;

    if (player != 0 && player->player != 0) {
        for (i = 0; i < 8; i++) {
            player->reach[i] = g_behaviorInitialPlayerDistance;
            player->clearance[i] = g_behaviorInitialPlayerDistance;
        }
        player->wheelProbeFrame = 0;
        player->wheelProbeReady = 1;
        player->length = g_behaviorInitialPlayerLevel;
    }
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU)
unsigned int func_8021113C_eu_padding_11D3C[1] = {
    0x00004021,
};
#endif
#if defined(VERSION_EU_X)
unsigned int func_8021113C_eu_padding_11D3C[1] = {
    0x8E03031C,
};
#endif
#endif

#if defined(VERSION_DE)
unsigned int func_8021111C_de_padding_11D1C[1] = {
    0x12ED5F05,
};
#endif
