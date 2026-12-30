#ifndef AI_NAV_ROUTECOST_ROUTECOST_H
#define AI_NAV_ROUTECOST_ROUTECOST_H
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"

void Nav_AccumulateNodeTickCosts(void);
void Nav_AddPickupCategoryCosts(void);
void Nav_SetLinkedActorNodeCosts(char *actor);
s32 Nav_UpdateRouteIntermediateGoal(AiController *owner);
#endif
