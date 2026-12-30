#ifndef OVLGAME_MATCH_MATCH_H
#define OVLGAME_MATCH_MATCH_H
#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"

void Match_ResetGameClockAndSelectSpawn(GameSession *gameSession);
void Match_ResetMatchControllerState(char *match);
void Match_StartMatchTransition(GameSession *session, s32 key);
#endif
