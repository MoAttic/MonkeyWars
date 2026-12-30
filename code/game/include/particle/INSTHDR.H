#ifndef PARTICLE_INSTHDR_H
#define PARTICLE_INSTHDR_H
#include "COMMON/PROBE.H"
#include "COMMON/OBJB.H"
extern void Insthdr_PlayActorGraphSound(void *actor, CVector3 position, s32 sound, f32 volume);
extern s32 Insthdr_GetModelPropertyFlag1(void *obj);
extern s32 Insthdr_GetModelPropertyFlag2(void *obj);

#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
CQuatern Insthdr_BuildActorGroundRotation(char *obj);
int Insthdr_GetModelCollisionFlag1(void *actorStorage);
s32 Insthdr_GetModelCollisionFlag1000(void *actorStorage);
int Insthdr_GetModelCollisionFlag20(void *actorStorage);
s32 Insthdr_GetModelCollisionFlag200(void *actorStorage);
s32 Insthdr_GetModelCollisionFlag2000(void *actorStorage);
int Insthdr_GetModelCollisionFlag400(void *actorStorage);
int Insthdr_GetModelCollisionFlag4000(void *actorStorage);
int Insthdr_GetModelCollisionFlag8(void *actorStorage);
int Insthdr_GetModelPropertyFlag200(void *actorStorage);
s32 Insthdr_GetSharedModelFlag100(void *actorStorage);
s32 Insthdr_GetSharedModelFlag20(void *actorStorage);
s32 Insthdr_GetSharedModelFlag40(void *actorStorage);
s32 Insthdr_GetSharedModelFlag80(void *actorStorage);
s32 Insthdr_HasActorTerritory(void *actorStorage);
s32 Insthdr_IsInactiveOrCollisionOption10(LevelActor *actor);
s32 Insthdr_IsInactiveOrCollisionOption2(LevelActor *actor);
s32 Insthdr_IsInactiveOrCollisionOption4(void *actor);
s32 Insthdr_IsInactiveOrCollisionOption800(LevelActor *actor);
s32 Insthdr_IsKindElevenEnabledForLocalMode(void *actorStorage);
void Insthdr_ResetInstanceRenderIndices(signed char *prop);
#endif
