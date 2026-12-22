#ifndef AI_NAV_ROAM_H
#define AI_NAV_ROAM_H
#include "AI/SOURCE.H"
extern void Nav_InitRoamingWithJumps(struct LevelActor *actor);
extern void Nav_ChooseNewRoamingGoal(void *actor);
extern void Nav_UpdateRoamingWithJumps(struct LevelActor *actor);
#endif
