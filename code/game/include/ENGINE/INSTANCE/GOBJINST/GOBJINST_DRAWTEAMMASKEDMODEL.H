#ifndef ENGINE_INSTANCE_GOBJINST_GOBJINST_DRAWTEAMMASKEDMODEL_H
#define ENGINE_INSTANCE_GOBJINST_GOBJINST_DRAWTEAMMASKEDMODEL_H
#include "COMMON/LEVEL_ACTOR.H"

struct Dest;
struct ActorRenderSettings;

void Gobjinst_DrawTeamMaskedModel(LevelActor *actor, struct Dest *unusedShadowContext, struct ActorRenderSettings *settings);
#endif
