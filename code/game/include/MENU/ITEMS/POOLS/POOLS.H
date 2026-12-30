#ifndef MENU_ITEMS_POOLS_POOLS_H
#define MENU_ITEMS_POOLS_POOLS_H
#include "COMMON/GAMEPLAY_CAMERA.H"

struct ScreenMessageOwner;

void Pools_InitGroupPools(struct ScreenMessageOwner *group);
void Pools_InitializeGameplayCamera(GameplayCamera *camera);
void Pools_ResetPlayers(struct ScreenMessageOwner *owner);
#include "TYPES.H"
void *Pools_RecycleModel(void *state);
void Pools_ResetActorPools(struct ScreenMessageOwner *owner, s32 actorCount);
#endif
