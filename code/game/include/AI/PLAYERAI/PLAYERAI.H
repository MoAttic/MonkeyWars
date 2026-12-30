#ifndef AI_PLAYERAI_PLAYERAI_H
#define AI_PLAYERAI_PLAYERAI_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
struct Dest;
struct ActorRenderSettings;

void Player_DrawPlayerBodyAndWeapon(LevelActor *actor, struct Dest *animationContext, struct ActorRenderSettings *settings);
void Player_ResetPlayerWeapons(SharedPlayer *player);
#endif
