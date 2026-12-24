#ifndef AI_NAV_ROAM_H
#define AI_NAV_ROAM_H
#include "COMMON/CALLBACK_TYPES.H"
#include "AI/SOURCE.H"
extern void Nav_InitRoamingWithJumps(struct SharedPlayer *sharedPlayer);
extern void Nav_ChooseNewRoamingGoal(void *actor);
extern void Nav_UpdateRoamingWithJumps(struct SharedPlayer *sharedPlayer);
#endif
