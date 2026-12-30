#ifndef ENGINE_SCENE_SCENE_SAMPLEVOLUMELIGHTING_H
#define ENGINE_SCENE_SCENE_SAMPLEVOLUMELIGHTING_H
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/PARTICLE_LIGHTING.H"

void Scene_FindLightVolumes(Shared_World *world, CVector3 *point, SceneLightVolume **volumes, s32 *total);
void Scene_SampleVolumeLighting(SceneLightVolume **volumes, s32 count, CVector3 *position, Shared_ParticleLighting *lighting);
void Scene_ShowResultsGoal(void);
void Scene_UpdateSelectionTransition(Shared_World *scene);
#endif
