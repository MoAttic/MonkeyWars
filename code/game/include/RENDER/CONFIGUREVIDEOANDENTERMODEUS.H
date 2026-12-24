#ifndef RENDER_CONFIGUREVIDEOANDENTERMODEUS_H
#define RENDER_CONFIGUREVIDEOANDENTERMODEUS_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT26DD8.H"
extern void Session_UpdateMode19(struct GameSession *gameSession);
extern void Session_DrawMode18(struct GameSession *gameSession);
extern void Session_InitializeMode18(struct GameSession *gameSession);
extern void Session_DrawMode19(struct GameSession *gameSession);
extern void Session_DrawTransitionMode(struct GameSession *gameSession);
extern void Session_UpdateMode18(struct GameSession *gameSession);
extern void Session_InitializeMode19(struct GameSession *gameSession);
extern void EmptyVideoModeHookUs(void);
#endif
