#ifndef AI_PLAYER_PLAYER_MOTION_STATE_TRANSITIONS_H
#define AI_PLAYER_PLAYER_MOTION_STATE_TRANSITIONS_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"

s32 Player_TryStartJump(void *player, LevelActor *actor);
s32 Playerai_TryEnterBodyFlagState(void *player, void *bodyActor);
s32 Playerai_TryEnterMotionFlagState(void *player, void *bodyActor);
#endif
