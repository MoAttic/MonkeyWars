#ifndef RENDER_UPDATEFADETRANSITION_H
#define RENDER_UPDATEFADETRANSITION_H
#include "COMMON/SESSIONHANDLERROW.H"
extern int IsModeThirteen(void);
extern void BeginSessionFadeIn(void *);

#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"
struct GameSession;
u8 *CopyString(u8 *destination, u8 *source);
void DrawSessionFade(struct GameSession *session);
void UpdateFadeTransition(GameSession *session);
#endif
