#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCHED_SKY_POSTSCREENMESSAGE_H
#define SCHED_SKY_POSTSCREENMESSAGE_H
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SCENE_EFFECT_POOL.H"
struct Block10 {
    s16 f28;
    s16 pad;
    s32 f2C;
    void *f30;
#line 91
    void *f34;
#line 92
};
#include "ANIM/ANIMATION_FRAME.H"
extern f32 Gsky_StepValueTowardTarget(s32 unused0, f32 value, f32 target, f32 step);
extern CCameraText *Sky_PostScreenMessage(void *owner, void *pool, u8 *text, s32 kind, f32 size, intptr_t target);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
