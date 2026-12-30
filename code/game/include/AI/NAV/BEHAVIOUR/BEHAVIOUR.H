#ifndef AI_NAV_BEHAVIOUR_BEHAVIOUR_H
#define AI_NAV_BEHAVIOUR_BEHAVIOUR_H
#include "COMMON/SHAREDCALLBACK5.H"

void Nav_ResetWheelProbeState(AiController *player);
void Nav_RunBehaviorHandler(void *aiController);
#endif
