#ifndef COMMON_SCENE_CALLS_H
#define COMMON_SCENE_CALLS_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

/* Scene, pool and pack functions that other units call. Each declaration repeats its definition. */
struct StaticObject;
typedef struct Shared_World Shared_World;
typedef struct Shared_ParticleLighting Shared_ParticleLighting;
typedef struct SceneEffect SceneEffect;
typedef struct EffectPoolNode EffectPoolNode;

extern void CScene_StartEventClips(Shared_World *scene, void *resource, s32 group, CVector3 pos, f32 scaleFirst,
                                   f32 scaleSecond);
extern int GetDirectoryEntry(int *directory, int bankOffset, int level);
extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);
extern void RecycleEffectNode(void *container, EffectPoolNode *node);
extern void RecycleGlobalEffectNode(SceneEffect *node);
extern void Rumble_FreeAllPoolNodes(void *effectPool);
extern s32 Rumble_TestActorStateBit(void *worldState, void *actorPointer);
extern s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 modelId);
extern void *Scene_GetActorDefinition(void *world, s32 index);
extern s32 Scene_GetIndexedModelResource(Shared_World *world, s32 type);
extern int Scene_GetModelIdAtIndex(void *world, int modelIndex);
extern void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out);
extern void Scene_SetLevelActorStateBit(void *world, s32 index, s32 actorIndex, s32 enabled);
extern void Scene_SetLevelRecordStateBit(void *world, struct StaticObject *object, s32 recordIndex);
#endif
