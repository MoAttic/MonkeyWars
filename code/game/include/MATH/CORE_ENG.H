#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MATH_CORE_ENG_H
#define MATH_CORE_ENG_H
#include "TYPES.H"
#include "COMMON/RECORD.H"

struct CommandListController {
    u8 padding000[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 8
    struct LinkedCommandEntry *entries; /* 0x08 */
#endif
#line 9
    u8 padding00C[0x3C];
    s32 progress; /* 0x48 */
    u8 padding04C[0x10];
    s32 state; /* 0x5C */
};
extern u32 g_numericWidgetClipLeft;
extern u32 g_numericWidgetClipTop;
extern u32 g_numericWidgetClipRight;
extern u32 g_numericWidgetClipBottom;
extern void ENG_SetClipBounds(unsigned int a0, unsigned int a1, unsigned int a2, unsigned int a3);
/* Elapsed game time in seconds; callers must preserve the floating return ABI. */
extern f64 ENG_GetTimeSeconds(void);

extern void ENG_RenderNoop(void);
extern void ENG_ResetRenderState(void);

extern void ENG_AdvanceFrameCounter(void);
extern void ENG_RegisterNumericWidgetClass(void);
extern int ENG_GetFrameCounter(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MATH_CORE_ENG_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MATH_CORE_ENG_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
