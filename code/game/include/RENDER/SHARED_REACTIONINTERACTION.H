#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_SHARED_REACTIONINTERACTION_H
#define RENDER_SHARED_REACTIONINTERACTION_H
#include "TYPES.H"
struct Shared_ReactionInteraction {
    void *sourceObject;
#line 6
    s32 damage;
    f32 magnitude;
    s32 damageFlags;
    void *shield;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
