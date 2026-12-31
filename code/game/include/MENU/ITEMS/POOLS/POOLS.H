#ifndef MENU_ITEMS_POOLS_POOLS_H
#define MENU_ITEMS_POOLS_POOLS_H
#include "COMMON/GAMEPLAY_CAMERA.H"

struct ScreenMessageOwner;

void Pools_InitGroupPools(struct ScreenMessageOwner *group);
void Pools_InitializeGameplayCamera(GameplayCamera *camera);
void Pools_ResetPlayers(struct ScreenMessageOwner *owner);
#include "TYPES.H"
void *Pools_RecycleModel(void *state);
/** Takes a camera from its player: its messages go back to the owner and the camera is free for Pools_RecycleModel. */
void Pools_ReleaseCamera(struct ScreenMessageOwner *owner, GameplayCamera *camera);
void Pools_ResetActorPools(struct ScreenMessageOwner *owner, s32 actorCount);
#endif
