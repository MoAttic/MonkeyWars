#ifndef AI_PLAYER_PLAYER_UPDATEFLOATINGSTATE_H
#define AI_PLAYER_PLAYER_UPDATEFLOATINGSTATE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

void Player_UpdateFloatingState(SharedPlayer *player, LevelActor *body, f32 frameStep);
#endif
