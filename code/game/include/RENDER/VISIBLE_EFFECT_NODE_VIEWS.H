#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_VISIBLE_EFFECT_NODE_VIEWS_H
#define RENDER_VISIBLE_EFFECT_NODE_VIEWS_H
#include "TYPES.H"
struct ActorPoolFreeListView {
    char pad0[0x3C00];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr freeHead;
#else
#line 6
    void * freeHead;
#endif
#line 7
#if __SIZEOF_POINTER__ > 4
    char pad3C00[GUEST_PAD(0x3C04 - 0x3C00 - sizeof(N64cGuestPtr))];
#else
#line 7
    char pad3C00[GUEST_PAD(0x3C04 - 0x3C00 - sizeof(void*))];
#endif
#line 8
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 8
    void * next;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    char pad3C04[GUEST_PAD(0x3C08 - 0x3C04 - sizeof(N64cGuestPtr))];
#else
#line 9
    char pad3C04[GUEST_PAD(0x3C08 - 0x3C04 - sizeof(void*))];
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr activeTail;
#else
#line 10
    void * activeTail;
#endif
#line 11
};
struct VisibleEffectNodeLinks {
    char pad0[0x1C8];
    s32 clearedWord;
    char pad1C8[0x1D0 - 0x1C8 - sizeof(s32)];
    s32 flags;
    char pad1D0[0x1D8 - 0x1D0 - sizeof(s32)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr previous;
#else
#line 18
    void * previous;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    char pad1D8[GUEST_PAD(0x1DC - 0x1D8 - sizeof(N64cGuestPtr))];
#else
#line 19
    char pad1D8[GUEST_PAD(0x1DC - 0x1D8 - sizeof(void*))];
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 20
    void * next;
#endif
#line 21
};
struct VisibleEffectPoolView {
    char pad0[0x3C04];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 24
    struct NodeGameFlowCollectVisibleEffectNodes *head;
#endif
#line 25
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_VISIBLE_EFFECT_NODE_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_VISIBLE_EFFECT_NODE_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
