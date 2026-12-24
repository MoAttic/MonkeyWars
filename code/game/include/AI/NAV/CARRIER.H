#ifndef AI_NAV_CARRIER_H
#define AI_NAV_CARRIER_H
#include "COMMON/CALLBACK_TYPES.H"
#include "AI/SOURCE.H"
struct LevelActor;
extern void Nav_FollowMarkerCarrierRoute(struct SharedPlayer *sharedPlayer);
extern void Nav_InitCarrierRoute(struct SharedPlayer *sharedPlayer);
#endif
