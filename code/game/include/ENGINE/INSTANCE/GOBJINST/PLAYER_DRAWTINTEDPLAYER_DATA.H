#ifndef ENGINE_INSTANCE_GOBJINST_PLAYER_DRAWTINTEDPLAYER_DATA_H
#define ENGINE_INSTANCE_GOBJINST_PLAYER_DRAWTINTEDPLAYER_DATA_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"

void Gobjinst_DrawActorModelWithViewEffects(LevelActor *actor, void *context, Lookup *lookup);
void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *actor, SharedPlayer *player, void *animationContext, Lookup *params);
#endif
