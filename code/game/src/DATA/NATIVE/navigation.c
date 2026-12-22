#include "COMMON/SHAREDCALLBACK5.H"

extern void Nav_ResetPatrolRouteSelection(void *object);
extern void Nav_UpdatePatrolRoute();
extern void Nav_InitTargetFollowing();
extern void Nav_UpdateTargetRouteFollow();
extern void Nav_InitRoamingWithJumps();
extern void Nav_UpdateRoamingWithJumps();
extern void Nav_InitPursuitStrafe();
extern void Nav_UpdatePursuitStrafe();
extern void Nav_InitRangedCombat();
extern void Nav_UpdateRangedCombat();
extern void Nav_InitCloseCombat();
extern void Nav_UpdateCloseCombat();
extern void Nav_InitCombatTargetApproach();
extern void Nav_ApproachCombatTargetAlongRoute();
extern void Nav_InitRetreatMovement();
extern void Nav_UpdateRetreatMovement();
extern void Nav_ResetObjectArrivalChase();
extern void Nav_UpdateObjectArrivalChase();
extern void Nav_InitUnclaimedMarkerSearch();
extern void Nav_SeekUnclaimedMarker();
extern void Nav_InitCarrierRoute();
extern void Nav_FollowMarkerCarrierRoute();
extern void Nav_InitTimedJumpRoute();
extern void Nav_UpdateTransientJumpRoute();
extern void Nav_InitNearbyUnrestrictedGoal();
extern void Nav_SeekNearbyUnrestrictedGoal();
extern void Nav_InitVisiblePursuit();
extern void Nav_UpdateVisiblePursuit();

AiBehaviourTable g_playerDefaultBehaviorTable = {
    .entries = {
        {0, Nav_ResetPatrolRouteSelection, Nav_UpdatePatrolRoute, {0}, 1.0f, 5, 0},
        {1, Nav_InitTargetFollowing, Nav_UpdateTargetRouteFollow, {0}, 1.0f, 5, 0},
        {2, Nav_InitRoamingWithJumps, Nav_UpdateRoamingWithJumps, {0}, 1.0f, 5, 0},
        {3, Nav_InitPursuitStrafe, Nav_UpdatePursuitStrafe, {0}, 1.0f, 5, 0},
        {4, Nav_InitRangedCombat, Nav_UpdateRangedCombat, {0}, 1.0f, 5, 0},
        {5, Nav_InitCloseCombat, Nav_UpdateCloseCombat, {0}, 1.0f, 5, 0},
        {6, Nav_InitCombatTargetApproach, Nav_ApproachCombatTargetAlongRoute, {0}, 1.0f, 5, 0},
        {7, Nav_InitRetreatMovement, Nav_UpdateRetreatMovement, {0}, 1.0f, 5, 0},
        {8, Nav_ResetObjectArrivalChase, Nav_UpdateObjectArrivalChase, {0}, 1.0f, 5, 0},
        {9, Nav_InitUnclaimedMarkerSearch, Nav_SeekUnclaimedMarker, {0}, 1.0f, 5, 0},
        {10, Nav_InitCarrierRoute, Nav_FollowMarkerCarrierRoute, {0}, 1.0f, 5, 0},
        {11, Nav_InitTimedJumpRoute, Nav_UpdateTransientJumpRoute, {0}, 1.0f, 5, 0},
        {12, Nav_InitNearbyUnrestrictedGoal, Nav_SeekNearbyUnrestrictedGoal, {0}, 1.0f, 5, 0},
        {13, Nav_InitVisiblePursuit, Nav_UpdateVisiblePursuit, {0}, 1.0f, 5, 0},
        {.id = -1}
    }
};
