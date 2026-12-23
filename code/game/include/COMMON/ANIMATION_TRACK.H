#ifndef COMMON_ANIMATION_TRACK_H
#define COMMON_ANIMATION_TRACK_H
#include "TYPES.H"
/* The model resource an animation track plays: the header words, then the pack the sampler reads. */
struct AnimationResourceHeader {
    u8 header[0x30];
    void *resource;
};
struct Anim;
struct Anim {
    f32 time;
    s16 current;
    s16 next;
    u16 frames;
    u8 blending;
    u8 active;
    s32 length;
    struct AnimationResourceHeader *resource;
};
#endif
