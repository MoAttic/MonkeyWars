#ifndef AI_NAV_PLAYER_PLAYER_H
#define AI_NAV_PLAYER_PLAYER_H
#include "COMMON/SHAREDCALLBACK5.H"

void Nav_SteerAlongRoute(AiController *controller);
void Nav_UpdatePlayerSteering(AiController *controller);
void Nav_UpdateTargetSteering(AiController *controller);
#endif
