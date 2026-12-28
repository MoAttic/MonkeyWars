#ifndef RENDER_PLAYER_SPAWN_PLACEMENT_H
#define RENDER_PLAYER_SPAWN_PLACEMENT_H
#include "COMMON/VECTOR3.H"
#include "TYPES.H"
struct SharedPlayer;
extern void Playerai_InitializeMovementAndAim(void *playerObject);
extern void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 model, s32 scale, s32 reset);
/** Stands a player at a place of the level in play, as a spawn does: it keeps its speed and looks along yaw. */
extern void Player_PlacePlayerAt(struct SharedPlayer *player, CVector3 *place, f32 yaw);
#endif
