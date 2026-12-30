#ifndef AI_PLAYER_PLAYER_FLY_AND_STANDING_STATES_H
#define AI_PLAYER_PLAYER_FLY_AND_STANDING_STATES_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

struct SharedPlayer;
struct LevelActor;

void Player_UpdateFlyMode(struct SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep);
void Player_UpdateStandingState(SharedPlayer *player, LevelActor *body, f32 frameStep);
#endif
