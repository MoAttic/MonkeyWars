#include "include_asm.h"
#include "TYPES.H"
#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/OVL1_D/NAV_INITVISIBLEPURSUIT.H"
#include "DATA/OVL1_D/NAV_UPDATEVISIBLEPURSUIT_Nav4.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

/* 000C99C4.CPP */
#if defined(VERSION_EU_X)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_EU_X)
unsigned int g_Ovldat2EncodedWords[5] = {
    0x00000000, 0x00000005, 0x00000005, 0x3FF00000, 0x00000000,
};
#endif

/* 800C873C.CPP */

/* 800C87B0.CPP */
#if defined(VERSION_US)
u32 k_Ovldat2ConstantWords[472] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x3F800000, 0x3F3504F3, 0x00000000, 0x3F3504F3, 0x3F800000, 0x00000000,
    0x00000000, 0x3F3504F3, 0x00000000, 0xBF3504F3, 0x00000000, 0x00000000,
    0xBF800000, 0xBF3504F3, 0x00000000, 0xBF3504F3, 0xBF800000, 0x00000000,
    0x00000000, 0xBF3504F3, 0x00000000, 0x3F3504F3, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection,
    (unsigned int)Wheel_AdvanceWheelProbe, (unsigned int)Nav_RefineBallisticAim, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, (unsigned int)Nav_UpdateRouteIntermediateGoal, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection,
    (unsigned int)Nav_CheckCloseAttackRoute, (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets,
    (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)UpdateCloseAttack, (unsigned int)Nav_AdvancePickupRouteSelection, (unsigned int)Nav_SelectWeaponFromThirdAmmoGroup,
    (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)UpdateCloseAttack,
    (unsigned int)Nav_AdvancePickupRouteSelection, (unsigned int)Nav_SelectWeaponFromSecondAmmoGroup, (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets,
    (unsigned int)Target_UpdateTargetSelection, (unsigned int)UpdateCloseAttack, (unsigned int)Nav_SelectWeaponFromFirstAmmoGroup, (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectSecondAmmoGroupVariantOne, (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectSecondAmmoGroupVariantTwo,
    (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)Nav_SelectPickupGoal, (unsigned int)Nav_RebuildRequestedGoalRoute,
    (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectSecondAmmoGroupVariantTwo, (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    (unsigned int)Nav_SelectCloseAttackPickupGoal, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectPlayerState, (unsigned int)Nav_SelectWeaponFromSecondAmmoGroup,
    (unsigned int)Nav_RefineBallisticAim, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, (unsigned int)Nav_SelectChaseObjectGoal, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection,
    (unsigned int)Nav_SelectWeaponFromSecondAmmoGroup, (unsigned int)Nav_RefineBallisticAim, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)Nav_SelectStationaryObjectGoal, (unsigned int)Nav_RebuildRequestedGoalRoute,
    (unsigned int)Nav_CollectEnemyTargets, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    (unsigned int)Nav_RebuildRequestedGoalRoute, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, (unsigned int)Nav_RebuildRequestedGoalRoute, (unsigned int)Nav_CollectEnemyTargets, (unsigned int)Target_UpdateTargetSelection, (unsigned int)Nav_SelectWeaponFromThirdAmmoGroup,
    (unsigned int)Nav_RefineBallisticAim, (unsigned int)Nav_SelectPlayerState, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x800C8870, 0x800C88C0,
    0x800C8910, 0x800C8960, 0x800C89B0, 0x800C8A00, 0x800C8A50, 0x800C8AA0,
    0x800C8AF0, 0x800C8B40, 0x800C8B90, 0x800C8BE0, 0x800C8C30, 0x800C8C80,
    0x4F545F46, 0x4C414765, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)Nav_ResetPatrolRouteSelection,
    (unsigned int)Nav_UpdatePatrolRoute, 0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
    0x00000001, (unsigned int)Nav_ResetTargetFollowStateDe, (unsigned int)Nav_UpdateTargetRouteFollow, 0x00000000, 0x00000000, 0x3F800000,
    0x00000005, 0x00000000, 0x00000002, (unsigned int)Nav_InitRoamingWithJumps, (unsigned int)Nav_UpdateRoamingWithJumps, 0x00000000,
    0x00000000, 0x3F800000, 0x00000005, 0x00000000, 0x00000003, (unsigned int)Nav_InitPursuitStrafe,
    (unsigned int)Nav_UpdatePursuitStrafe, 0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
    0x00000004, (unsigned int)Nav_InitRangedCombat, (unsigned int)Nav_UpdateRangedCombat, 0x00000000, 0x00000000, 0x3F800000,
    0x00000005, 0x00000000, 0x00000005, (unsigned int)Nav_InitCloseCombat, (unsigned int)Nav_UpdateCloseCombat, 0x00000000,
    0x00000000, 0x3F800000, 0x00000005, 0x00000000, 0x00000006, (unsigned int)Nav_InitCombatTargetApproach,
    (unsigned int)Nav_ApproachCombatTargetAlongRoute, 0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
    0x00000007, (unsigned int)Nav_InitRetreatMovement, (unsigned int)Nav_UpdateRetreatMovement, 0x00000000, 0x00000000, 0x3F800000,
    0x00000005, 0x00000000, 0x00000008, (unsigned int)Nav_ResetObjectArrivalChase, (unsigned int)Nav_UpdateObjectArrivalChase, 0x00000000,
    0x00000000, 0x3F800000, 0x00000005, 0x00000000, 0x00000009, (unsigned int)Nav_InitUnclaimedMarkerSearch,
    (unsigned int)Nav_SeekUnclaimedMarker, 0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
    0x0000000A, (unsigned int)Nav_InitCarrierRoute, (unsigned int)Nav_FollowMarkerCarrierRoute, 0x00000000, 0x00000000, 0x3F800000,
    0x00000005, 0x00000000, 0x0000000B, (unsigned int)Nav_InitTimedJumpRoute, (unsigned int)Nav_UpdateTransientJumpRoute, 0x00000000,
    0x00000000, 0x3F800000, 0x00000005, 0x00000000, 0x0000000C, (unsigned int)Nav_InitNearbyUnrestrictedGoal,
    (unsigned int)Nav_SeekNearbyUnrestrictedGoal, 0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
    0x0000000D, (unsigned int)Nav_InitVisiblePursuit, (unsigned int)Nav_UpdateVisiblePursuit, 0x00000000, 0x00000000, 0x3F800000,
    0x00000005, 0x00000000, 0xFFFFFFFF, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
#endif

/* 800C8858.CPP */
#if defined(VERSION_EU)
unsigned int k_Ovldat2EncodedWords[22] = {
    0x41700000, 0x00269390, 0x40240000, 0x00000000, 0x40590000, 0x00000000, 0x40C38800, 0x00000000,
    0x4197D784, 0x00000000, 0x4341C379, 0x37E08000, 0x4693B8B5, 0xB5056E17, 0x4D384F03, 0xE93FF9F5,
    0x5A827748, 0xF9301D32, 0x75154FDD, 0x7F73BF3C, 0x46A00000, 0x40449BA6,
};
#endif
