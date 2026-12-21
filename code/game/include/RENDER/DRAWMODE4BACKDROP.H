#ifndef RENDER_DRAWMODE4BACKDROP_H
#define RENDER_DRAWMODE4BACKDROP_H
#include "COMMON/INTEGERSTATEB0.H"
struct GameSession;
extern void DrawMode6(void);
extern void AdvanceToModeEight(struct GameSession *session);
extern void ResetMode11Items(s32 sessionAddress);
extern void ResetMode9Items(int sessionAddress);
extern void UpdateMode6(void);
struct GameSession;
extern void DrawMode8Session(struct GameSession *session);
extern void DrawMode9Session(void *session);
extern void HandleMode7Transition(struct GameSession *session);
extern void UpdateMode8(void);
extern void ResetMode4Effects(void);
extern void ResetMode5Items(s32 sessionAddress);
extern void SetMode7AudioState(void);
extern void InitializeMode6(void);
extern void DrawMode4Backdrop(void);
#endif
