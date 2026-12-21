#include "PORT/PTR_OPS.H"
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
    void *frame;
#line 18
} Shared_AnimInfo;
void Textload_ReadTextureAnimationInfo(void *resource, Shared_AnimInfo *info);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
