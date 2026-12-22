#include "PORT/PTR_OPS.H"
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
    void *next;
#line 20
};

struct Results;
typedef struct Results Results;


struct NodeGameFlowCollectVisibleEffectNodes;
typedef struct NodeGameFlowCollectVisibleEffectNodes NodeGameFlowCollectVisibleEffectNodes;

struct Results;
struct Results {
    char pad0[0x144];
    void *nodes[512];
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
    s8 modelVariant;
    s8 pad2;
    s8 material;
    s16 model;
    CVector3 position;
    void *owner;
    void *definition;
    CVector3 rotation;
    CVector3 motionAngles;
    void *attached;
    s32 motionState;
    s32 motionIndex;
    f32 floorHeight;
    CVector3 floorDirection;
    s32 resource;
    s32 animation;
    s32 frame;
    s32 frameState;
    void *renderResource;
    char pad64[4];
    char matrices[4][0x40];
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
    f32 height;
    u16 flags;
    char pad19E[2];
    f32 scaleTime;
    f32 frameDelta;
    char lights[24];
    s32 scene;
    void *cached;
    s32 effectState;
    f32 lifetime;
    f32 lifetimeState;
    s32 state;
    void *counter;
    void *prev;
    void *next;
    char pad1E0[0x110];
    void *ref;
    unsigned char padding2F4[4];
};

struct SceneEffect;
struct CAnimPool {
    SceneEffect DynAnims[32]; /* 0x0000 */
    IntrusiveList FreeList; /* 0x5F00 */
    IntrusiveList UsedList; /* 0x5F14 */
};
struct EffectSlotPool;
#define EFFECT_SLOTS 32
#define EFFECT_STRIDE 0x1E0
struct EffectSlot {
    s8 active;
    s8 modelVariant;
    s8 pad2;
    s8 material;
    s16 model;
    CVector3 position;
    void *owner;
    void *definition;
    CVector3 rotation;
    CVector3 motionAngles;
    void *attached;
    s32 motionState;
    s32 motionIndex;
    f32 floorHeight;
    CVector3 floorDirection;
    s32 resource;
    s32 animation;
    s32 frame;
    s32 frameState;
    void *renderResource;
    char pad64[4];
    char matrices[4][0x40];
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
    f32 height;
    u16 flags;
    char pad19E[2];
    f32 scaleTime;
    f32 frameDelta;
    char lights[24];
    s32 scene;
    void *cached;
    s32 effectState;
    f32 lifetime;
    f32 lifetimeState;
    s32 state;
    void *counter;
    void *prev;
    void *next;
};
struct EffectSlotPool {
    struct EffectSlot slots[EFFECT_SLOTS];
    void *free;
#line 150
    void *head;
#line 151
    void *tail;
#line 152
};

struct EffectPoolNode;
typedef struct EffectPoolNode EffectPoolNode;



struct EffectPoolNode;
struct EffectPoolNode {
    char instanceStorage[464];
    unsigned int flags;
    void *reference_count;
#line 164
    void *previous;
#line 165
    void *next;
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
#if defined(__has_include)
#endif
#endif
