#ifndef RENDER_SETN64_STARTROUND_H
#define RENDER_SETN64_STARTROUND_H
#include "COMMON/OBJRECAT26DD8.H"
struct RoundSessionItemStateView {
    char pad0[0x26DB8];
    s32 reservedWord;
    char pad26DB8[0x1C];
    s32 selectionKeyBase;
};
extern void SetN64_ResetMode10Items(s32 worldAddress);
extern void SetN64_DrawMode11Session(void *session);
extern void SetN64_DrawMode10Session(void *session);
extern void SetN64_DrawMode12Session(void *session);
extern void SetN64_ResetMode12Items(int sessionAddress);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_SETN64_STARTROUND_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_SETN64_STARTROUND_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
