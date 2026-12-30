#ifndef OVLGAME_PLAYER_PLAYER_STARTPLAYERANIMATION_H
#define OVLGAME_PLAYER_PLAYER_STARTPLAYERANIMATION_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

void Player_StartPlayerAnimation(SharedPlayer *animatedPlayer, s32 animationState);
void Player_ReleaseObjectHandles(SharedPlayer *player);
#endif
