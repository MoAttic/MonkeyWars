#ifndef AI_NAV_FARTHEST_H
#define AI_NAV_FARTHEST_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/SELF.H"
extern void Nav_UpdateRetreatMovement(struct SharedPlayer *sharedPlayer);
extern void Nav_InitCombatTargetApproach(struct SharedPlayer *sharedPlayer);
extern void Nav_SeekUnclaimedMarker(struct SharedPlayer *sharedPlayer);
extern void Nav_SeekNearbyUnrestrictedGoal(struct SharedPlayer *sharedPlayer);
struct SharedPlayer;
extern void Nav_ApproachCombatTargetAlongRoute(struct SharedPlayer *sharedPlayer);
extern void Nav_InitRetreatMovement(struct SharedPlayer *sharedPlayer);
extern void Nav_InitNearbyUnrestrictedGoal(struct SharedPlayer *sharedPlayer);
extern void Nav_InitUnclaimedMarkerSearch(struct SharedPlayer *sharedPlayer);
#endif
