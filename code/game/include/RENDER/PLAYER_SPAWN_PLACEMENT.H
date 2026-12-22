#ifndef RENDER_PLAYER_SPAWN_PLACEMENT_H
#define RENDER_PLAYER_SPAWN_PLACEMENT_H
#include "TYPES.H"
struct SharedPlayer;
extern void Playerai_InitializeMovementAndAim(void *playerObject);
extern void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 model, s32 scale, s32 reset);
#endif
