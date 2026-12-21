#ifndef COMMON_ANIMATION_TRACK_H
#define COMMON_ANIMATION_TRACK_H
#include "TYPES.H"
struct Anim;
struct Anim {
    s32 time;
    s16 current;
    s16 next;
    u16 frames;
    u8 blending;
    u8 active;
    s32 length;
    void *resource;
#line 72
};
#endif
