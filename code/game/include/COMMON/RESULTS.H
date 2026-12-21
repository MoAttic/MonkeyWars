#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_RESULTS_H
#define COMMON_RESULTS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
struct NodeGameFlowCollectVisibleEffectNodes;
struct NodeGameFlowCollectVisibleEffectNodes {
    char pad0[0x17C];
    f32 x0;
    f32 x1;
    f32 x2;
    f32 y0;
    f32 y1;
    f32 y2;
    char pad194[8];
    u16 flags; /* 0x19C: StaticObject flags */
    char pad19E[0x1A0 - 0x19E];
    char pad1A0[0x3C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 19
    struct NodeGameFlowCollectVisibleEffectNodes *next;
#endif
#line 20
};

struct Results;
typedef struct Results Results;


struct NodeGameFlowCollectVisibleEffectNodes;
typedef struct NodeGameFlowCollectVisibleEffectNodes NodeGameFlowCollectVisibleEffectNodes;

struct Results;
struct Results {
    char pad0[0x144];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nodes[512];
#else
#line 32
    NodeGameFlowCollectVisibleEffectNodes *nodes[512];
#endif
#line 33
    s32 count;
};




extern float g_effectDefaultUpperBound;

struct ActorPoolFreeListView;


struct SceneEffect;
typedef struct SceneEffect SceneEffect;


struct VisibleEffectNodeLinks;
typedef struct VisibleEffectNodeLinks VisibleEffectNodeLinks;

struct VisibleEffectNodeLinks;



struct VisibleEffectPoolView;
struct NodeGameFlowCollectVisibleEffectNodes;


struct SceneEffect;
struct ActorDefinitionHeader;
struct SceneEffect {
    s8 active;
    char pad1[3];
    s16 model;
    char pad6[2];
    CVector3 position;
    s32 owner;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 68
    struct ActorDefinitionHeader *definition;
#endif
#line 69
    CVector3 rotation;
    char pad28[0x28];
    s32 resource;
    s32 animation;
    s32 frame;
    s32 frameState;
    char pad60[0x108];
    s32 collisionState;
    f32 collisionScale;
    s32 collisionFlags;
    s32 angle;
    s32 angleState;
    f32 minX;
    f32 minY;
    f32 minZ;
    f32 maxX;
    f32 maxY;
    f32 maxZ;
    s32 boundsState;
    char pad198[4];
    u16 flags;
    char pad19E[0x26];
    s32 effectState;
    f32 lifetime;
    f32 lifetimeState;
    s32 state;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr counter;
#else
#line 95
    s32 *counter;
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 96
    struct SceneEffect *prev;
#endif
#line 97
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 97
    struct SceneEffect *next;
#endif
#line 98
    char pad1E0[0x110];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ref;
#else
#line 99
    signed int * ref;
#endif
#line 100
    unsigned char padding2F4[4];
};

struct SceneEffect;
struct EffectSlotPool;
/* The world record opens with a pool of 32 effect slots of 0x1E0 bytes each (Effect_InitEffectPool). */
#define EFFECT_SLOTS 32
#define EFFECT_STRIDE 0x1E0
/* One 0x1E0-byte slot of that pool: the leading fields of SceneEffect, with the free/live list links. */
struct EffectSlot {
    s8 active;
    char pad1[3];
    s16 model;
    char pad6[2];
    CVector3 position;
    s32 owner;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 116
    struct ActorDefinitionHeader *definition;
#endif
#line 117
    CVector3 rotation;
    char pad28[0x28];
    s32 resource;
    s32 animation;
    s32 frame;
    s32 frameState;
    char pad60[0x108];
    s32 collisionState;
    f32 collisionScale;
    s32 collisionFlags;
    s32 angle;
    s32 angleState;
    f32 minX;
    f32 minY;
    f32 minZ;
    f32 maxX;
    f32 maxY;
    f32 maxZ;
    s32 boundsState;
    char pad198[4];
    u16 flags;
    char pad19E[0x26];
    s32 effectState;
    f32 lifetime;
    f32 lifetimeState;
    s32 state;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr counter;
#else
#line 143
    s32 *counter;
#endif
#line 144
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 144
    struct EffectSlot *prev;
#endif
#line 145
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 145
    struct EffectSlot *next;
#endif
#line 146
};
struct EffectSlotPool {
    struct EffectSlot slots[EFFECT_SLOTS];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr free;
#else
#line 149
    struct EffectSlot *free;
#endif
#line 150
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 150
    struct EffectSlot *head;
#endif
#line 151
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 151
    struct EffectSlot *tail;
#endif
#line 152
};

struct EffectPoolNode;
typedef struct EffectPoolNode EffectPoolNode;



struct EffectPoolNode;
struct EffectPoolNode {
    char instanceStorage[464];
    unsigned int flags;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr reference_count;
#else
#line 163
    int *reference_count;
#endif
#line 164
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr previous;
#else
#line 164
    struct EffectPoolNode *previous;
#endif
#line 165
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 165
    struct EffectPoolNode *next;
#endif
#line 166
};






struct ActorPoolFreeListView;
typedef struct ActorPoolFreeListView ActorPoolFreeListView;






struct EffectSlotPool;
typedef struct EffectSlotPool EffectSlotPool;


struct VisibleEffectPoolView;
typedef struct VisibleEffectPoolView VisibleEffectPoolView;

/* Resident resource chunks have two count/stride words followed by byte payload. */
typedef struct ResidentDataChunk {
    s32 width;
    s32 count;
    u8 data[1];
} ResidentDataChunk;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_RESULTS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_RESULTS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
