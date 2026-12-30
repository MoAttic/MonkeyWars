#ifndef OVLGAME_SCENE_SCENE_RELOCATEPARTICLEEFFECTDATA_H
#define OVLGAME_SCENE_SCENE_RELOCATEPARTICLEEFFECTDATA_H
#include "COMMON/WORLD.H"

struct ResourceLoadRequest;

void Scene_DispatchSelectedEntityKinds(Shared_World *world);
void Scene_ResolveFrameItemReferences(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
#endif
