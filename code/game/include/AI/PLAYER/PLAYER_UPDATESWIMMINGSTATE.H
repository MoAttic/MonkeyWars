#ifndef AI_PLAYER_PLAYER_UPDATESWIMMINGSTATE_H
#define AI_PLAYER_PLAYER_UPDATESWIMMINGSTATE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct LevelActor;

void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep);
#endif
