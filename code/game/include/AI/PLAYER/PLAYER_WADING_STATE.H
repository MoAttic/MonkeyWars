#ifndef AI_PLAYER_PLAYER_WADING_STATE_H
#define AI_PLAYER_PLAYER_WADING_STATE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

void Player_UpdateWadingState(SharedPlayer *player, LevelActor *body, f32 frameStep);
#endif
