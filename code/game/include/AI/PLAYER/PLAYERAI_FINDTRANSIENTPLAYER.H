#ifndef AI_PLAYER_PLAYERAI_FINDTRANSIENTPLAYER_H
#define AI_PLAYER_PLAYERAI_FINDTRANSIENTPLAYER_H
#include <stdint.h>
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"

void Playerai_CreditDamageSource(SharedPlayer *damagedPlayer, TransientPlayerDamagePacket *damagePacket);
void Playerai_DrawAimMarker(SharedPlayer *player, uint32_t rgb);
void Playerai_DrawPlayersForView(void *world, void *view);
void Playerai_DrawViewPlayer(void *world, void *view);
void *Playerai_FindTransientPlayer(CPlayerPool *context);
void Playerai_UpdatePlayerRenderResources(void *pool, void *world);
void Playerai_UpdateViewPlayerProjection(void *roundContext, void *entity);
#include "TYPES.H"
struct CPlayerPool_t;
struct SharedPlayer;
void *Playerai_GetFirstPlayer(void *world);
void Playerai_RotatePlayerPoseBuffers(struct CPlayerPool_t *playerPool);
s32 Playerai_SelectCharacterSound(struct SharedPlayer *player, s32 baseSoundId);
#endif
