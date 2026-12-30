#ifndef OVLGAME_SCENE_OVLSCENE_FINDPLACEDOBJECTSBYKEY_H
#define OVLGAME_SCENE_OVLSCENE_FINDPLACEDOBJECTSBYKEY_H
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_PLACEMENT.H"

s32 Scene_FindNearestPlacedObject(Shared_World *world, f32 *position, s32 kind, Shared_Placed *out);
void Scene_LoadPreviewBufferB(Shared_World *state);
#endif
