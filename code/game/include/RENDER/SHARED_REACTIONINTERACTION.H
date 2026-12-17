#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_SHARED_REACTIONINTERACTION_H
#define RENDER_SHARED_REACTIONINTERACTION_H
#include "TYPES.H"
struct Shared_ReactionInteraction {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sourceObject;
#else
#line 5
    void* sourceObject;
#endif
#line 6
    s32 damage;
    f32 magnitude;
    s32 damageFlags;
    s32 shield;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_SHARED_REACTIONINTERACTION_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_SHARED_REACTIONINTERACTION_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
