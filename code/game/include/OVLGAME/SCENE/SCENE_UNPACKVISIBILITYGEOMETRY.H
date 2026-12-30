#ifndef OVLGAME_SCENE_SCENE_UNPACKVISIBILITYGEOMETRY_H
#define OVLGAME_SCENE_SCENE_UNPACKVISIBILITYGEOMETRY_H
#include "COMMON/WORLD.H"

struct ResourceLoadRequest;

void Scene_FreeSceneResources(Shared_World *sceneToFree);
void Scene_LoadSceneLight(Shared_World *scene);
void Scene_UnpackVisibilityGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
#endif
