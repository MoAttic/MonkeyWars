#ifndef DATA_WEAPON_CALLBACKS_PLAYERAI_INITIALIZEPLAYERHEALTH_H
#define DATA_WEAPON_CALLBACKS_PLAYERAI_INITIALIZEPLAYERHEALTH_H
#include "COMMON/OBJRECV5.H"
extern float g_playerTargetFacingEaseRate;

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct LevelActor;
struct SharedPlayer;
void Playerai_UpdateHazardDamage(SharedPlayer *player, struct LevelActor *unusedBodyActor, f32 frameStep);
void Playerai_UpdateTargetFacing(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep);
#endif
