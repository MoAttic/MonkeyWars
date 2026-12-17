#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_FRAME_SEQUENCE_H
#define MENU_FRAME_SEQUENCE_H
#include "TYPES.H"
struct FrontendArchiveHandleView;
typedef struct FrameSequence FrameSequence;
struct FrameSequence {
    char pad0[0x44];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 8
    struct FrontendArchiveHandleView *target;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr frames;
#else
#line 9
    s32 *frames;
#endif
#line 10
    s32 frame;
    s32 count;
    s32 elapsed;
    s32 duration;
    s32 flags;
    s32 loops;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_FRAME_SEQUENCE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_FRAME_SEQUENCE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
