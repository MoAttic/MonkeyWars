#ifndef OVLGAME_PLAYER_PLAYER_PLACEPLAYERFORROUND_H
#define OVLGAME_PLAYER_PLAYER_PLACEPLAYERFORROUND_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct SharedPlayer;

void Player_PlacePlayerForRound(SharedPlayer *player);
void Player_UpdateRunEndPlayer(struct SharedPlayer *player);
#endif
