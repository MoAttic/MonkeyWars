#ifndef ENGINE_SCENE_SCENE_DRAWTRANSPARENTOBJECTS_H
#define ENGINE_SCENE_SCENE_DRAWTRANSPARENTOBJECTS_H
#include "TYPES.H"
#include "COMMON/WORLD.H"

void Scene_DrawTransparentObjects(Shared_World *world, void *camera);
void Scene_NativeLavaLights(f32 x, f32 y, f32 z);
void Scene_NativePropLights(f32 x, f32 y, f32 z);
#endif
