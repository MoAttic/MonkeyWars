#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_VISIBLE_EFFECT_NODE_VIEWS_H
#define RENDER_VISIBLE_EFFECT_NODE_VIEWS_H
#include "TYPES.H"
struct ActorPoolFreeListView {
    char pad0[0x3C00];
    void *freeHead;
#line 7
#line 8
    void *next;
#line 9
#line 10
    void *activeTail;
#line 11
};
struct VisibleEffectNodeLinks {
    char pad0[0x1C8];
    s32 clearedWord;
    char pad1C8[0x1D0 - 0x1C8 - sizeof(s32)];
    s32 flags;
    char pad1D0[0x1D8 - 0x1D0 - sizeof(s32)];
    void *previous;
#line 19
#line 20
    void *next;
#line 21
};
struct VisibleEffectPoolView {
    char pad0[0x3C04];
    void *head;
#line 25
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
