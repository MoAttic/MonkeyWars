#ifndef RENDER_GAMEFLOW_H
#define RENDER_GAMEFLOW_H
#include "COMMON/SESSIONHANDLERROW.H"
extern void BeginFrameDisplayList(void *world);
struct GameSession;
extern void RunGameLoop(struct GameSession *session);
#endif
