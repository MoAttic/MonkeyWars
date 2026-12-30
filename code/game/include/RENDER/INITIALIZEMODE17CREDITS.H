#ifndef RENDER_INITIALIZEMODE17CREDITS_H
#define RENDER_INITIALIZEMODE17CREDITS_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT26DD8.H"
extern void Session_InitializeMode16Credits(struct GameSession *gameSession);
extern void Session_InitializeMode17Credits(struct GameSession *gameSession);

struct GameSession;
void Session_DrawMode16Credits(struct GameSession *session);
void Session_DrawMode17Credits(struct GameSession *session);
void Session_HandleMode16CreditsInput(struct GameSession *session);
void Session_HandleMode17CreditsInput(struct GameSession *session);
#endif
