#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef OVLGAME_RENDER_BUFFER_RESOURCES_H
#define OVLGAME_RENDER_BUFFER_RESOURCES_H
#include "TYPES.H"
struct CacheResourceBlockView;
/* The render buffer record (g_renderResourceRecord): the resource handles behind the render globals. */
struct RenderBufferResources {
    s32 ready;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr displayLists;
#else
#line 8
    struct CacheResourceBlockView *displayLists;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr fifo;
#else
#line 9
    struct CacheResourceBlockView *fifo;
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr frameBuffers[3];
#else
#line 10
    struct CacheResourceBlockView *frameBuffers[3];
#endif
#line 11
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr zBuffer;
#else
#line 11
    struct CacheResourceBlockView *zBuffer;
#endif
#line 12
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr audioHeap;
#else
#line 12
    struct CacheResourceBlockView *audioHeap;
#endif
#line 13
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_RENDER_BUFFER_RESOURCES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_RENDER_BUFFER_RESOURCES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
