#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_SESSION_HANDLER_AND_RENDER_STATE_H
#define RENDER_SESSION_HANDLER_AND_RENDER_STATE_H
#include "TYPES.H"
#include "COMMON/RENDERSETTINGS.H"
#include "COMMON/DISPLAY.H"
/* One state-dispatch row in g_sessionUpdateHandlers, stride 0xC. */
typedef struct SessionHandlerRow {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr update;
#else
#line 8
    void (*update)(void *);
#endif
#line 9
    char reserved4[8];
} SessionHandlerRow;
struct SessionPlayerItemResetView {
    char pad0[0x25580];
    char playerPool;
    char pad25580[0x255C8 - 0x25580 - sizeof(char)];
    char actorPools;
};
typedef struct RenderState {
    union { Frame views[4]; Display display; } ring; char pad500[0x2688C]; RenderSettings settings; char pad26DB0[4]; s32 handle;
    char pad26DB8[0x10]; s32 enabled, reservedTransitionState, transitionBlocked, clockPaused;
} RenderState;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_SESSION_HANDLER_AND_RENDER_STATE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_SESSION_HANDLER_AND_RENDER_STATE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
