#ifndef AI_PLAYER_PLAYER_LANDING_AND_MOTION_RESETS_H
#define AI_PLAYER_PLAYER_LANDING_AND_MOTION_RESETS_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"

struct SharedPlayer;
struct LevelActor;

void Player_ResetStunAndReleaseHandles(struct SharedPlayer *widget, struct LevelActor *unusedBodyActor);
void Player_UpdateFloatPose(struct SharedPlayer *playerState, LevelActor *actor, f32 frameStep);
#endif
