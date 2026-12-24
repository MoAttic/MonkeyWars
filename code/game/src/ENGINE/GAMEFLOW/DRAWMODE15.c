#include "include_asm.h"
#include "COMMON/OBJRECAT26DD8.H"
#include "RENDER/DRAWMODE15.H"

void Session_UpdateActiveSession(struct GameSession *unusedGameSession) {
}
#if defined(VERSION_US_REV1)
void Session_InitializeMode15Revision1(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_US_REV1)
void Session_UpdateMode15Revision1(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_US_REV1)
void Session_DrawMode15Revision1(struct GameSession *unusedGameSession) {
}
#endif

#if !(defined(VERSION_US_REV1))
void InitializeMode15(void) {
}
#endif

#if !(defined(VERSION_US_REV1))
void UpdateMode15(void) {
}
#endif

#if !(defined(VERSION_US_REV1))
void DrawMode15(void) {
}
#endif
