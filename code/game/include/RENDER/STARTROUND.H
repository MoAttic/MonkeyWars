#ifndef RENDER_STARTROUND_H
#define RENDER_STARTROUND_H
#include "COMMON/OBJRECAT26DD8.H"
struct RoundSessionItemStateView {
    char pad0[0x26DB8];
    s32 reservedWord;
    char pad26DB8[0x1C];
    s32 selectionKeyBase;
};
extern void Session_ResetMode10Items(void *sessionAddress);
extern void Session_DrawMode11Session(void *session);
extern void Session_DrawMode10Session(void *session);
extern void Session_DrawMode12Session(void *session);
extern void Session_ResetMode12Items(void *sessionAddress);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
