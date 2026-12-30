#ifndef ENGINE_SCENE_DRAWTRANSITIONCOLOROVERLAY_H
#define ENGINE_SCENE_DRAWTRANSITIONCOLOROVERLAY_H
#include "COMMON/COLORENTRY.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "COMMON/WORLD.H"
extern void *Scene_GetEffectCurveRecord(Shared_World *world, s32 index);
extern s32 Scene_CollectMatchingLevelActors(Shared_World *container, s32 key0, s32 key1, s32 key2, struct LevelActor **out, s32 max);

#include "TYPES.H"
void Scene_ClearTypeThreeActorStateBits(void *world);
void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind);
char *Scene_GetPlatformRoute(void *world, s32 index);
void Scene_SetTypeThreeActorStateBits(void *world);
#endif
