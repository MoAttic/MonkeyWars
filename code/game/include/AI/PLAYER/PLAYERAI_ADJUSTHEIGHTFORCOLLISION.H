#ifndef AI_PLAYER_PLAYERAI_ADJUSTHEIGHTFORCOLLISION_H
#define AI_PLAYER_PLAYERAI_ADJUSTHEIGHTFORCOLLISION_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

void Playerai_UpdateCrouchClearance(SharedPlayer *player, LevelActor *actor, s32 unused, s32 *flags, f32 frameStep);
#endif
