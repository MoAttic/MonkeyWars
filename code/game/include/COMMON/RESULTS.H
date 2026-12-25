#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RESULTS_H
#define COMMON_RESULTS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include <stddef.h>




extern float g_effectDefaultUpperBound;



struct SceneEffect;
typedef struct SceneEffect SceneEffect;








struct SceneEffect;
struct ActorDefinitionHeader;
struct SceneEffect {
    s8 active;
    s8 modelVariant;
    s8 pad2;
    s8 material;
    s16 model;
    CVector3 position;
    void *room; /* floor polygon, StaticObject.room */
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

/* A slot of the animated scene actor pool: the whole actor, then the slot's links in the pool's lists and the spawn
 * count its spawner keeps. The links follow the actor because spawning clears and fills every field of it. */
typedef struct SceneActor {
    LevelActor actor;
    void *prev;
    void *next;
    s32 *ref;
} SceneActor;
struct CAnimPool {
    SceneActor DynAnims[32];
    IntrusiveList FreeList;
    IntrusiveList UsedList;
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
    void *room; /* floor polygon, StaticObject.room */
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
    SceneEffect *free;
    SceneEffect *head;
    SceneEffect *tail;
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












struct EffectSlotPool;
typedef struct EffectSlotPool EffectSlotPool;



/* Resident resource chunks have two count/stride words followed by byte payload. */
typedef struct ResidentDataChunk {
    s32 width;
    s32 count;
    u8 data[1];
} ResidentDataChunk;
/* Two s32 words (8 bytes) then the payload at offset 8, matching the 8-byte NavigationBuffer and RouteRelationBytes
 * headers the readers step over. u8 data[1] pads the struct to the 4-byte alignment of the s32 words: 8 + 1 -> 12. */
_Static_assert(offsetof(ResidentDataChunk, data) == 8, "resident data chunk payload");
_Static_assert(sizeof(ResidentDataChunk) == 12, "resident data chunk record");
#if defined(__has_include)
#endif
#endif
