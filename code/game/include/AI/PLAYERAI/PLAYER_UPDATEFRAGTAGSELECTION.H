#ifndef AI_PLAYERAI_PLAYER_UPDATEFRAGTAGSELECTION_H
#define AI_PLAYERAI_PLAYER_UPDATEFRAGTAGSELECTION_H
#include "TYPES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"

void Player_DrawFragTagAssignmentIcon(const void *view);
void Player_ReleaseWaitingPlayer(CPlayerPool *round);
void Player_UpdateFragTagSelection(s8 *world);
void Playerai_DrawPlayerModelsForView(CPlayerPool *game, void *view);
void Playerai_UpdateRoundLimits(CPlayerPool *world);
void Playerai_UpdateViewModelBounds(void *game, void *view);
void Playerai_StopInactivePlayerSounds(char *game);
bool Playerai_ZeroLimitWins(const CPlayerPool *world);
#endif
