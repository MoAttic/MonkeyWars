#ifndef RENDER_DRAWMODE15_H
#define RENDER_DRAWMODE15_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT26DD8.H"
extern void Session_UpdateActiveSession(struct GameSession *gameSession);
extern void Session_DrawMode15Revision1(struct GameSession *gameSession);
extern void Session_UpdateMode15Revision1(struct GameSession *gameSession);
extern void Session_InitializeMode15Revision1(struct GameSession *gameSession);
extern void InitializeMode15(void);
extern void UpdateMode15(void);
extern void DrawMode15(void);
#endif
