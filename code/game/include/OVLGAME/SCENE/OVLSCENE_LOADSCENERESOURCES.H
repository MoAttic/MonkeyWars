#ifndef OVLGAME_SCENE_OVLSCENE_LOADSCENERESOURCES_H
#define OVLGAME_SCENE_OVLSCENE_LOADSCENERESOURCES_H
#include "TYPES.H"
#include "COMMON/WORLD.H"

void Scene_LoadSceneResources(Shared_World *sceneToLoad, s32 cartridgeBankKey);
void Scene_RefreshPackTables(Shared_World *world);
#endif
