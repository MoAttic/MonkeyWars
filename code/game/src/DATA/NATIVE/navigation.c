#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/CALLBACK_TYPES.H"

extern PlayerBehaviorCallback Nav_ApproachCombatTargetAlongRoute;
extern PlayerBehaviorCallback Nav_FollowMarkerCarrierRoute;
extern PlayerBehaviorCallback Nav_InitCarrierRoute;
extern PlayerBehaviorCallback Nav_InitCloseCombat;
extern PlayerBehaviorCallback Nav_InitCombatTargetApproach;
extern PlayerBehaviorCallback Nav_InitNearbyUnrestrictedGoal;
extern PlayerBehaviorCallback Nav_InitPursuitStrafe;
extern PlayerBehaviorCallback Nav_InitRangedCombat;
extern PlayerBehaviorCallback Nav_InitRetreatMovement;
extern PlayerBehaviorCallback Nav_InitRoamingWithJumps;
extern PlayerBehaviorCallback Nav_InitTargetFollowing;
extern PlayerBehaviorCallback Nav_InitTimedJumpRoute;
extern PlayerBehaviorCallback Nav_InitUnclaimedMarkerSearch;
extern PlayerBehaviorCallback Nav_InitVisiblePursuit;
extern PlayerBehaviorCallback Nav_ResetObjectArrivalChase;
extern PlayerBehaviorCallback Nav_ResetPatrolRouteSelection;
extern PlayerBehaviorCallback Nav_SeekNearbyUnrestrictedGoal;
extern PlayerBehaviorCallback Nav_SeekUnclaimedMarker;
extern PlayerBehaviorCallback Nav_UpdateCloseCombat;
extern PlayerBehaviorCallback Nav_UpdateObjectArrivalChase;
extern PlayerBehaviorCallback Nav_UpdatePatrolRoute;
extern PlayerBehaviorCallback Nav_UpdatePursuitStrafe;
extern PlayerBehaviorCallback Nav_UpdateRangedCombat;
extern PlayerBehaviorCallback Nav_UpdateRetreatMovement;
extern PlayerBehaviorCallback Nav_UpdateRoamingWithJumps;
extern PlayerBehaviorCallback Nav_UpdateTargetRouteFollow;
extern PlayerBehaviorCallback Nav_UpdateTransientJumpRoute;
extern PlayerBehaviorCallback Nav_UpdateVisiblePursuit;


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
