#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef ANIM_ANIMATION_FRAME_H
#define ANIM_ANIMATION_FRAME_H
#include "TYPES.H"

/* Published animation descriptor prefix; callers receive a frame pointer. */
struct Shared_AnimFrame {
    u8 kind;
    u8 frameDuration;
    u8 shiftS;
    u8 shiftT;
    u8 primitiveMinimumLod;
    u8 materialCombineKind;
};
typedef struct Shared_AnimInfo {
    s32 count;
    s32 variationCount;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr frame;
#else
#line 17
    struct Shared_AnimFrame *frame;
#endif
#line 18
} Shared_AnimInfo;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ANIM_ANIMATION_FRAME_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ANIM_ANIMATION_FRAME_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
