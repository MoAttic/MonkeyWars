#ifndef AI_PLAYER_PLAYER_BUILDPLAYERVIEWTRANSFORM_H
#define AI_PLAYER_PLAYER_BUILDPLAYERVIEWTRANSFORM_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"

void Player_AllocPlayerList(PlayerList *list, int count);
void Player_BuildPlayerOrientation(SharedPlayer *player, CQuatern *output);
void Player_BuildPlayerViewTransform(SharedPlayer *player, f32 out[4][4]);
void Player_UpdateWorldPlayers(CPlayerPool *world);
#endif
