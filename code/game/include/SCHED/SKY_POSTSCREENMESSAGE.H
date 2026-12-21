#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCHED_SKY_POSTSCREENMESSAGE_H
#define SCHED_SKY_POSTSCREENMESSAGE_H
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Rotor {
    char pad0[0xC];
    void *descriptor;
#line 9
    u16 mask;
    char pad12[0xA];
    f32 angleA;
    f32 angleB;
    char pad24[0x1E4];
    f32 throttle;
    f32 phase;
    f32 speed;
    f32 phaseScale;
    char pad218[4];
    f32 trim;
};
struct SkyEffectSortValueView {
    char pad0[0x210];
    float sortValue;
};
#include "COMMON/SCENE_EFFECT_POOL.H"
struct Reusable {
    s32 reservedWord;
    char pad4[0x10];
    s32 collisionCounter;
    char pad18[0x70];
    s32 reservedWord2;
    char pad8C[0x10];
    s32 reservedWord3;
    char padA0[0x10];
    s32 reservedWord4;
    s32 reservedWord5;
    char padB8[0xC];
    s32 reservedWord6;
};
struct BlockVirtualFreeVirtualRegion {
    s16 type;
    s16 pad;
    s32 value;
    void *data;
#line 59
};
struct PagerState {
    struct PagerCounters counters;
    s16 f20;
    char pad22[2];
    OSMesgQueue completion; /* pager completion queue, 0x18 bytes at +0x24 (g_resourcePagerCompletionQueue) */
    OSMesg list0Data[33];
    char queue[0x2F0 - 0xC0]; /* dispatcher task record (Vhandler_PagerDispatcherStep) */
    char pool[0x4F0 - 0x2F0]; /* its unused stack bytes */
    char queueData[0x720 - 0x4F0]; /* page read task record (Vhandler_PageLoadStep) */
    char pool2[0x920 - 0x720]; /* its unused stack bytes */
    SlotVirtualInitializePagerEuroExtended slots[24];
    OSMesgQueue jobs;
    OSMesg list1Data[8];
    OSMesgQueue pending;
    OSMesg list2Data[8];
    Channels channels[8];
    void *head;
#line 77
    union { s32 fBF4; void *tail; };
#line 78
    u8 lookup[256];
    ControllerInitStatusBytes entries[24];
    struct Region regions; /* the first page region: ROM pages at source, slot map lookup */
    s16 fD70;
    s16 fD72;
    char padD74[4];
};
extern struct PagerState g_resourcePager;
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
extern CCameraText *Sky_PostScreenMessage(void *owner, void *pool, u8 *text, s32 kind, f32 size, s32 target);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
