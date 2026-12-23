#ifndef GOBJINST_PLAYER_DRAWTINTEDPLAYER_DATA_H
#define GOBJINST_PLAYER_DRAWTINTEDPLAYER_DATA_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OBJRECV5.H"
struct SharedPlayer;
extern void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *actor, struct SharedPlayer *player, void *animationContext, Draw *params);
extern void Gobjinst_DrawBlendPartsWithViewEffects(TintedPlayerRenderActor *actor, s32 drawView, void *animationContext, Lookup *params);
#endif
