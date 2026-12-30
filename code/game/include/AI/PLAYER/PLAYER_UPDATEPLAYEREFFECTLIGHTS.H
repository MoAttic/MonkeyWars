#ifndef AI_PLAYER_PLAYER_UPDATEPLAYEREFFECTLIGHTS_H
#define AI_PLAYER_PLAYER_UPDATEPLAYEREFFECTLIGHTS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

s32 Player_EffectLightKind(const void *pattern);
void Player_UpdatePlayerEffectLights(SharedPlayer *player);
void Playerai_DrawAimHud(SharedPlayer *player, void *view);
#endif
