#ifndef ENGINE_INSTANCE_GOBJINST_GOBJINST_H
#define ENGINE_INSTANCE_GOBJINST_GOBJINST_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/ACCESS_S8_10F.H"

s32 Gobjinst_ChooseAnimationVariant(LevelActor *owner, s32 animationKind, s32 excludedEntry);
s32 Gobjinst_HasClearInstancePath(ActorInstanceHeader *actorState, CVector3 position, UnicolMotionSettings *collisionSettings);
s32 Gobjinst_HasClearPathToActor(ActorInstanceHeader *from, ActorInstanceHeader *to);
void Gobjinst_InitializeActor(char *obj, s32 model, s32 kind, s32 unused, void *info, s32 effect, void *owner, f32 heading, CVector3 pos, s32 flags, CVector3 extent, CVector3 offset);
s32 Gobjinst_ProbeActorMovement(ActorInstanceHeader *actorState, CVector3 position, char **out);
void Gobjinst_ReadActorMotionIndex(void *record);
#endif
