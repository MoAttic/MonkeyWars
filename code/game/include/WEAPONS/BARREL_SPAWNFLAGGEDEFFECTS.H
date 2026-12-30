#include "COMMON/RUNTIME_DECLARATIONS.H"
#ifndef WEAPONS_BARREL_SPAWNFLAGGEDEFFECTS_H
#define WEAPONS_BARREL_SPAWNFLAGGEDEFFECTS_H
#include "COMMON/RUNTIME_DECLARATIONS.H"

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR3.H"
struct Dest;
void Barrel_FindOffsetApproachPosition(void *actor, s32 unused, void *target, SharedPlayer *player, void *positionOut, void **modelFlagsOut);
f32 Barrel_GetFlatDistanceSquared(LevelActor *actor, CVector3 point);
void Barrel_RunDamageHook(void *actor, struct Dest *callbackState, void *damage);
void Barrel_SetLoopingSound(void *actor, void *stateController, s32 sixth);
void Barrel_SpawnEffectsFromMask(SharedPlayer *actor, s32 unused1, s32 effectMask, s32 *entry);
#endif
