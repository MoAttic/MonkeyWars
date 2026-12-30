#ifndef AI_NAV_PLAYER_SCALED_UPDATETARGETPITCH_H
#define AI_NAV_PLAYER_SCALED_UPDATETARGETPITCH_H
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/SHAREDPLAYER.H"

s32 Scaled_AdvanceNodeQueue(AiController *queue);
void Scaled_ClearAuxiliaryBehaviorState(AiController *controller);
void Scaled_ClearNodeQueue(AiController *controller);
f32 Scaled_DistanceToNode(AiController *controller, s32 nodeId);
CVector3 *Scaled_GetControllerPosition(AiController *controller);
f32 Scaled_GetDifficultyEngagementAdjustment(AiController *controller);
f32 Scaled_GetScaledAggression(AiController *controller);
f32 Scaled_GetScaledAttackRange(AiController *controller);
void Scaled_HandlePlayerTimeout(SharedPlayer **brain);
int Scaled_IsBehaviorStateEight(AiController *object);
s32 Scaled_MatchesBehaviorStateFilter(AiController *controller);
f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *controller);
void Scaled_SetBehaviorTable(AiController *object, AiBehaviourTable *value);
s32 Scaled_SetBehaviourState(AiController *controller, s32 behaviourId);
void Scaled_SetPitchFromAngle(AiController *controller, float amount);
f32 Scaled_UpdateDifficultyAimJitter(void *aiController);
void Scaled_UpdateTargetPitch(AiController *brain);
#endif
