#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SYSTEM_VIDEO_CONTEXT_VIEWS_H
#define SYSTEM_VIDEO_CONTEXT_VIEWS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct VideoContextEventView {
    char pad0[2];
    s16 f2;
    char pad4[0xC];
    s32 f10;
    s32 f14;
};
struct __OSViContext {
    u16 state;
    u16 retraceCount;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr framep;
#else
#line 15
    void *framep;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modep;
#else
#line 16
    void *modep;
#endif
#line 17
    u32 control;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr msgq;
#else
#line 18
    Opaque_OSMesgQueue *msgq;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr msg;
#else
#line 19
    void * msg;
#endif
#line 20
};
#endif
