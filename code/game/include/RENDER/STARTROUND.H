#ifndef RENDER_STARTROUND_H
#define RENDER_STARTROUND_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT26DD8.H"
extern void Session_ResetMode10Items(struct GameSession *gameSession);
extern void Session_DrawMode11Session(struct GameSession *gameSession);
extern void Session_DrawMode10Session(struct GameSession *gameSession);
extern void Session_DrawMode12Session(struct GameSession *gameSession);
extern void Session_ResetMode12Items(struct GameSession *gameSession);
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/GAME_SESSION.H"
struct GameSession;
void Session_HandleMode10Input(struct GameSession *session);
void Session_HandleMode11Input(struct GameSession *session);
void Session_HandleMode12Input(struct GameSession *session);
void Session_ResumeSelectedSession(GameSession *unused);
void Session_StartRound(GameSession *session);
#endif
