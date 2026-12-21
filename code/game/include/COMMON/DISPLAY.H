#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_DISPLAY_H
#define COMMON_DISPLAY_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SCHEDULER_TASK.H"
/* A ring frame keeps the cache slot until the scheduler completes its native scene. */
typedef struct Frame Frame;
struct Frame {
    char pad0[0x14];
    CVector3 direction; /* 0x014: SetN64_SetFrameDirection */
    OSScTask_s task; /* 0x020 */
    char pad088[0x68];
    OSScMsg done; /* 0x0F0: type 2 */
    GUEST_FIELD(void *) colorImage; /* 0x110 */
    u32 resourceSlot; /* 0x114 */
    char pad118[0xC];
    u32 ticks; /* 0x124: retrace count when the frame was built */
    char pad128[4];
    GUEST_FIELD(Frame *) previous; /* 0x12C */
    GUEST_FIELD(Frame *) next; /* 0x130 */
    char pad134[0xC];
};
/* The frame ring at the start of the game session g_gameSession. */
typedef struct Display Display;
struct Display {
    Frame frames[3];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr current;
#else
#line 31
    Frame *current; /* 0x3C0 */
#endif
#line 32
};
#if __SIZEOF_POINTER__ > 4
/* manual-region: frame-layout */
/* sched_glue.c reads the three frames of the session as the guest record: 0x140 bytes each, with the buffer, the
 * resource slot and the duration at these offsets. */
_Static_assert(sizeof(Frame) == 0x140, "frame descriptor size");
_Static_assert(__builtin_offsetof(Frame, colorImage) == 0x110, "frame colorImage offset");
_Static_assert(__builtin_offsetof(Frame, resourceSlot) == 0x114, "frame resource slot offset");
_Static_assert(__builtin_offsetof(Frame, ticks) == 0x124, "frame ticks offset");
#endif
#line 33
/* g_currentRenderFrame is the session's ring.current (g_gameSession + 0x3C0 in every version). Code reads it as
 * g_gameSession.ring.current; this scalar name stays only where the ROM schedules the load as a plain scalar
 * (MIXED: Camera_DrawActiveViews, SetN64_DrawIntroBackdrop, SetN64_DrawMode4Backdrop move it while building the frame). */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_currentRenderFrame;
#else
#line 53
extern Frame *g_currentRenderFrame;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_currentTaskFrame;
#else
#line 54
extern Frame *g_currentTaskFrame; /* the frame being built */
#endif
#if __SIZEOF_POINTER__ > 4
extern u32 g_schedulerFramebufferSchedule[];
#else
#line 42
extern Frame *g_schedulerFramebufferSchedule[]; /* built frames waiting for their buffer swap */
#endif
#line 43
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_DISPLAY_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_DISPLAY_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
