#include "PORT/PTR_OPS.H"
#line 1
#ifndef OVLGAME_RENDER_BUFFER_RESOURCES_H
#define OVLGAME_RENDER_BUFFER_RESOURCES_H
#include "TYPES.H"
struct CacheResourceBlockView;
/* The render buffer record (g_renderResourceRecord): the resource handles behind the render globals. */
struct RenderBufferResources {
    s32 ready;
    void *displayLists;
#line 9
    void *fifo;
#line 10
    void *frameBuffers[3];
#line 11
    void *zBuffer;
#line 12
    void *audioHeap;
#line 13
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
