#ifndef ENGINE_INSTANCE_GAMEOBJECT_LOADMODEL_H
#define ENGINE_INSTANCE_GAMEOBJECT_LOADMODEL_H
#include "TYPES.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
extern void Gobjinst_MoveActorWithContactCallback(char *, CVector3 *, f32);
extern void Gobjinst_PrefetchModel(void *modelDirectory, s32 directoryBank, s32 modelIndex, void **pins, s32 *pinCount);

void Gobjinst_LoadModel(void *actorStorage, s32 *modelDirectory, s32 directoryBank, s32 extra);
#endif
