#ifndef RENDER_TIMED_SESSION_TRANSITIONS_H
#define RENDER_TIMED_SESSION_TRANSITIONS_H
#include "COMMON/INTEGERSTATEB0.H"
struct GameSession;
extern void Session_DrawRoundTimeoutSession(struct GameSession *session);
extern void Session_AdvanceToModeFour(struct GameSession *value);
extern void Session_InitializeMode2(void);
extern void OnMode5DrawComplete(void *session);
extern void Session_AdvanceToModeFive(struct GameSession *session);
extern void Session_DrawIntroBackdrop(void);
extern s32 CheckTimedSessionTransition(struct GameSession *session, f32 limit, s32 eight, s32 transitionCode);
extern void Scene_ResetTransitionViewport(void);
extern void DrawSessionWithAttractTimeout(void *session);
#endif
