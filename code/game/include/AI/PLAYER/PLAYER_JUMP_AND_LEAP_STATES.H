#ifndef AI_PLAYER_PLAYER_JUMP_AND_LEAP_STATES_H
#define AI_PLAYER_PLAYER_JUMP_AND_LEAP_STATES_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

struct LevelActor;
struct SharedPlayer;

void Player_BeginJump(SharedPlayer *player, struct LevelActor *bodyActor);
void Player_StartMovingOnStickInput(struct SharedPlayer *player, struct LevelActor *bodyActor);
void Player_UpdateGroundMoveState(struct SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep);
void Player_UpdateJumpAscent(struct SharedPlayer *player, LevelActor *actor, f32 frameStep);
void Player_UpdateLateralLeap(struct SharedPlayer *player, LevelActor *actor, f32 frameStep);
#endif
