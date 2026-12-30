#ifndef AI_PLAYER_PLAYER_DEATH_H
#define AI_PLAYER_PLAYER_DEATH_H
#include "TYPES.H"

struct SharedPlayer;

void Playerai_HandlePlayerDeath(struct SharedPlayer *player, void *attacker, s32 damageFlags, s32 state);
#endif
