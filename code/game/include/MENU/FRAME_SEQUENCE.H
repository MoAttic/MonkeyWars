#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_FRAME_SEQUENCE_H
#define MENU_FRAME_SEQUENCE_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct FrontendArchiveHandleView;
typedef struct FrameSequence FrameSequence;
struct FrameSequence {
    char pad0[__builtin_offsetof(struct Element, defaultFocus)];
    void *target;
#line 9
    void *frames;
#line 10
    s32 frame;
    s32 count;
    s32 elapsed;
    s32 duration;
    s32 flags;
    s32 loops;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
