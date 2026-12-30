#ifndef RENDER_DRAWMODE4BACKDROP_H
#define RENDER_DRAWMODE4BACKDROP_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/INTEGERSTATEB0.H"
struct GameSession;
extern void Session_AdvanceToModeEight(struct GameSession *gameSession);
extern void Session_ResetMode11Items(struct GameSession *gameSession);
extern void Session_ResetMode9Items(struct GameSession *gameSession);
extern void Session_UpdateMode6(struct GameSession *gameSession);
struct GameSession;
extern void Session_DrawMode8Session(struct GameSession *gameSession);
extern void Session_DrawMode9Session(struct GameSession *gameSession);
extern void Session_HandleMode7Transition(struct GameSession *gameSession);
extern void Session_ResetMode4Effects(struct GameSession *gameSession);
extern void Session_ResetMode5Items(struct GameSession *gameSession);
extern void Session_SetMode7AudioState(struct GameSession *gameSession);
extern void Session_DrawMode4Backdrop(struct GameSession *gameSession);

#include "COMMON/GAME_SESSION.H"
void AdvanceBootOnPress(GameSession *session);
void Session_DrawMode5Session(struct GameSession *session);
void Session_HandleMode5Input(struct GameSession *session);
void Session_HandleMode9Input(struct GameSession *session);
void Session_InitializeMode8Scene(struct GameSession *owner);
#endif
