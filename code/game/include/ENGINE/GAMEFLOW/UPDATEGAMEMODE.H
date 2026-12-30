#ifndef ENGINE_GAMEFLOW_UPDATEGAMEMODE_H
#define ENGINE_GAMEFLOW_UPDATEGAMEMODE_H
#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"

void BeginModeTransition(GameSession *session, s32 targetMode);
void UpdateGameMode(void *session);
#endif
