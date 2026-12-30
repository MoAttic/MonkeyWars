#ifndef ENGINE_GAMEFLOW_DRAWCOLORRECTANGLE_H
#define ENGINE_GAMEFLOW_DRAWCOLORRECTANGLE_H
#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"

void DrawColorRectangle(void *unused, u8 *color, s32 left, s32 top, s32 right, s32 bottom);
void ResetSessionPlayerPools(void *owner, s32 count, s32 force_active);
void SelectSpawnAndStartSession(GameSession *gameSession, s32 target);
#endif
