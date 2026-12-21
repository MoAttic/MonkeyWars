#ifndef RENDER_DRAWMODE4BACKDROP_H
#define RENDER_DRAWMODE4BACKDROP_H
#include "COMMON/INTEGERSTATEB0.H"
struct GameSession;
extern void Session_DrawMode6(void);
extern void Session_AdvanceToModeEight(struct GameSession *session);
extern void Session_ResetMode11Items(void *sessionAddress);
extern void Session_ResetMode9Items(void *sessionAddress);
extern void Session_UpdateMode6(void);
struct GameSession;
extern void Session_DrawMode8Session(struct GameSession *session);
extern void Session_DrawMode9Session(void *session);
extern void Session_HandleMode7Transition(struct GameSession *session);
extern void Session_UpdateMode8(void);
extern void Session_ResetMode4Effects(void);
extern void Session_ResetMode5Items(void *sessionAddress);
extern void Session_SetMode7AudioState(void);
extern void Session_InitializeMode6(void);
extern void Session_DrawMode4Backdrop(void);
#endif
