#ifndef AI_PLAYER_DRAWTINTEDPLAYER_H
#define AI_PLAYER_DRAWTINTEDPLAYER_H
#include "COMMON/OBJRECV5.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"

struct SharedPlayer;
extern void Player_TransferRandomInventoryItems(struct SharedPlayer *player, Receiver *receiver);
extern void Player_DrawTintedPlayer(LevelActor *actor, void *animationContext, Draw *draw);
extern void Playerai_UpdateDamageTimers(void *actor);
#endif
