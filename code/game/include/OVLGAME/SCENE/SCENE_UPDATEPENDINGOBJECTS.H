#ifndef OVLGAME_SCENE_SCENE_UPDATEPENDINGOBJECTS_H
#define OVLGAME_SCENE_SCENE_UPDATEPENDINGOBJECTS_H
#include "COMMON/WORLD.H"

void Scene_LoadSelectionLighting(Shared_World *state);
void Scene_SetSelection(void *storage, int selection, int mode);
void Scene_UpdatePendingObjects(Shared_World *pendingWorld);
#endif
