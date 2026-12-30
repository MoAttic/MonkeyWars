#ifndef ENGINE_EVENTS_EVENTS_SPAWNATTACHEDEFFECT_H
#define ENGINE_EVENTS_EVENTS_SPAWNATTACHEDEFFECT_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "RENDER/RANGENODE.H"
#include "COMMON/BOX_CONTACT.H"

void Events_PlayTeamEffect(void *actorArg, void *sourceArg, s32 unused, CVector3 position, EventCounterParameters params);
void Events_SpawnAttachedEffect(void *sourceArg, void *hostArg, s32 unused, CVector3 position, ContactEffectStyle spawnParamsBits);
void Events_SpawnPositionedEffect(void *unused0, void *targetActorArg, s32 unused2, CVector3 unused3, ContactEffectStyle effectParamsBits);
#endif
