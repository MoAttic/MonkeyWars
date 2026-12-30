#ifndef AI_PLAYER_DRAWTINTEDPLAYER_H
#define AI_PLAYER_DRAWTINTEDPLAYER_H
#include "TYPES.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"

struct SharedPlayer;
struct Lookup;
extern void Player_DrawTintedPlayer(LevelActor *actor, void *animationContext, struct Lookup *draw);
extern void Playerai_UpdateDamageTimers(void *actor, f32 frameStep);

#include "COMMON/SHAREDPLAYER.H"
void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount);
#endif
