#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_DISPLAY_H
#define COMMON_DISPLAY_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GFX.H"
#include "COMMON/SCHEDULER_TASK.H"
/* One frame of the three-frame display ring, 0x140 bytes: its RSP task (and a second one when dual), the message
   the scheduler sends back when the frame is done, its color image and its display lists. */
typedef struct Frame Frame;
struct Frame {
    char pad0[0x14];
    CVector3 direction; /* 0x014: SetN64_SetFrameDirection */
    OSScTask_s task; /* 0x020 */
    OSScTask_s secondTask; /* 0x088 */
    OSScMsg done; /* 0x0F0: type 2 */
    GUEST_FIELD(void *) colorImage; /* 0x110 */
    GUEST_FIELD(Gfx *) commands; /* 0x114 */
    GUEST_FIELD(Gfx *) secondCommands; /* 0x118 */
    u32 commandBytes; /* 0x11C */
    u32 secondCommandBytes; /* 0x120 */
    u32 ticks; /* 0x124: retrace count when the frame was built */
    s32 dual; /* 0x128: the frame also sends secondTask */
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
 * display list and the duration at these offsets. */
_Static_assert(sizeof(Frame) == 0x140, "frame descriptor size");
_Static_assert(__builtin_offsetof(Frame, colorImage) == 0x110, "frame colorImage offset");
_Static_assert(__builtin_offsetof(Frame, commands) == 0x114, "frame commands offset");
_Static_assert(__builtin_offsetof(Frame, ticks) == 0x124, "frame ticks offset");
#endif
#line 33
/* g_currentRenderFrame is the session's ring.current (g_gameSession + 0x3C0 in every version). Code reads it as
 * g_gameSession.ring.current; this scalar name stays only where the ROM schedules the load as a plain scalar
 * (MIXED: Camera_DrawActiveViews, SetN64_DrawIntroBackdrop, SetN64_DrawMode4Backdrop move it across Gfx stores). */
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
#include "PORT/GUEST_ADDRESS.H"
extern u32 g_displayListBufferZero, g_displayListBufferOne;
extern u32 g_secondaryDisplayListBufferOne, g_secondaryDisplayListBufferZero;
static inline Gfx *displayListBuffer(u32 address) {
    return n64c_guest_to_host(address, sizeof(Gfx));
}
#else
#line 38
extern Gfx *g_displayListBufferZero, *g_displayListBufferOne; /* command buffers, alternating per frame */
extern Gfx *g_secondaryDisplayListBufferOne, *g_secondaryDisplayListBufferZero; /* second command buffers */
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_graphicsMicrocodeDataSize;
#else
#line 68
extern u64 *g_graphicsMicrocodeDataSize; /* RSP output buffer */
#endif
extern s32 g_graphicsMicrocodeTextSize; /* its size */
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
