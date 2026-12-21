#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCHED_SKY_POSTSCREENMESSAGE_H
#define SCHED_SKY_POSTSCREENMESSAGE_H
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Rotor {
    char pad0[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr descriptor;
#else
#line 8
    struct CROMSkyLayer *descriptor;
#endif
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
struct Scene {
    u8 reserved000[0x8A0];
    IntrusiveList freeObjects; /* +0x8A0; probe 20261019T012545644265Z */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr objects;
#else
#line 28
    struct SkyLayerRuntimeView *objects; /* active-list head, +0x8B4 */
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr lastObject;
#else
#line 29
    struct SkyLayerRuntimeView *lastObject;
#endif
#line 30
    s32 objectPrevOffset, objectNextOffset;
    s32 count;
    u16 effectMask; /* +0x8C8: Sky_UpdateSceneEffects */
    u8 reserved8CA[2];
};
struct SkyEffectObjectListsView {
    unsigned char padding_0[2208];
    IntrusiveList sceneEffects;
    IntrusiveList inactiveSceneEffects;
};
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 58
    void *data;
#endif
#line 59
};
struct PagerState {
    struct PagerCounters counters;
    s16 f20;
    char pad22[2];
    OSMesgQueue completion; /* pager completion queue, 0x18 bytes at +0x24 (g_resourcePagerCompletionQueue) */
    char list0Data[0xC0 - 0x3C];
    char queue[0x2F0 - 0xC0]; /* dispatcher task record (Vhandler_PagerDispatcherStep) */
    char pool[0x4F0 - 0x2F0]; /* its unused stack bytes */
    char queueData[0x720 - 0x4F0]; /* page read task record (Vhandler_PageLoadStep) */
    char pool2[0x920 - 0x720]; /* its unused stack bytes */
    SlotVirtualInitializePagerEuroExtended slots[24];
    OSMesgQueue jobs;
    char list1Data[0xAD8 - 0xAB8];
    OSMesgQueue pending;
    char list2Data[0xB10 - 0xAF0];
    Channels channels[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 76
    ResourcePageMapping *head; /* pager LRU list (head, tail), appended by Virtual_AppendPageChainNode; = g_pagerLruHead */
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
    union { s32 fBF4; N64cGuestPtr tail; };
#else
#line 77
    union { s32 fBF4; ResourcePageMapping *tail; };
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr f30;
#else
#line 90
    void *f30;
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr f34;
#else
#line 91
    void **f34;
#endif
#line 92
};
struct AnimationInfo {
    s32 frameCount;
    char pad0[0x4 - 0x0 - sizeof(s32)];
    s32 reservedWord;
    char pad4[0x8 - 0x4 - sizeof(s32)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr frames;
#else
#line 98
    void * frames;
#endif
#line 99
};
extern f32 Gsky_StepValueTowardTarget(s32 unused0, f32 value, f32 target, f32 step);
extern CCameraText *Sky_PostScreenMessage(void *owner, void *pool, u8 *text, s32 kind, f32 size, s32 target);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCHED_SKY_POSTSCREENMESSAGE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCHED_SKY_POSTSCREENMESSAGE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
