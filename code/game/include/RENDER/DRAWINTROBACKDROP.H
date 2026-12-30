#ifndef RENDER_DRAWINTROBACKDROP_H
#define RENDER_DRAWINTROBACKDROP_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/GAME_SESSION.H"
struct GameSession;
void Session_AdvanceIntroForMemorySize(GameSession *session);
void Session_ClearSessionPlayerPools(struct GameSession *owner);
void Session_ResetSceneForIntro(struct GameSession *owner);
void Session_UpdateBootPakProbe(struct GameSession *session);
#endif
