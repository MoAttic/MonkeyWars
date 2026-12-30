#ifndef AI_PLAYER_PLAYERAI_UPDATEWALKINGMOVEMENT_H
#define AI_PLAYER_PLAYERAI_UPDATEWALKINGMOVEMENT_H
#include "TYPES.H"

struct SharedPlayer;
struct LevelActor;

void Playerai_UpdateWalkingMovement(struct SharedPlayer *playerContext, struct LevelActor *bodyContext, f32 frameStep);
#endif
