#ifndef AI_NAV_CARRIER_H
#define AI_NAV_CARRIER_H
#include "AI/SOURCE.H"
struct LevelActor;
extern void Nav_FollowMarkerCarrierRoute(struct LevelActor *actor);
extern void Nav_InitCarrierRoute(struct LevelActor *actor);
#endif
