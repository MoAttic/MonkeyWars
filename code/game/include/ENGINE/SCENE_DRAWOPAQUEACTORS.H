#ifndef ENGINE_SCENE_DRAWOPAQUEACTORS_H
#define ENGINE_SCENE_DRAWOPAQUEACTORS_H
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SCENERECAT10C0.H"
extern void Scene_ChangeInstanceModel(struct Shared_World *world, void *drawnActor, s32 modelId, s32 extra);
extern s32 Scene_TestCurrentSecondaryLevelBit(struct Shared_World *world, s32 bitIndex);
extern void Scene_SetCurrentSecondaryLevelBit(struct Shared_World *world, s32 bitIndex, s32 enabled);

#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "PORT/PARTICLE_PASS.H"
struct Shared_World;
void Scene_DrawOpaqueActors(Shared_World *scene, void *camera);
void Scene_DrawWorldParticles(void *world, void *view);
void Scene_DrawWorldParticlesPass(void *world, void *view, ParticlePass pass);
char *Scene_GetLinkedResourceSection(void *world, s32 resourceId);
u32 Scene_GetModelSectionTwoIndex(Shared_World *world, void *record);
void *Scene_GetStridedWorldRecord(struct Shared_World *object, int index);
#endif
