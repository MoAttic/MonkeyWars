#ifndef AI_NAV_TARGETFOLLOW_H
#define AI_NAV_TARGETFOLLOW_H
#include "COMMON/CALLBACK_TYPES.H"
#include "AI/SOURCE.H"

struct SharedPlayer;
extern void Nav_InitTargetFollowing(struct SharedPlayer *sharedPlayer);

extern void Nav_UpdateTargetRouteFollow(struct SharedPlayer *sharedPlayer);
extern void Nav_ResetTargetFollowStateDe(void * object);
#endif
