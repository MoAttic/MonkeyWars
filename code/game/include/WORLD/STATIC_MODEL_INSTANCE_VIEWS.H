#include "PORT/PTR_OPS.H"
#line 1
#ifndef WORLD_STATIC_MODEL_INSTANCE_VIEWS_H
#define WORLD_STATIC_MODEL_INSTANCE_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MANAGER.H"
struct Access_s32_50 {
    char pad[0x50];
    s32 field;
};

struct ModelEffectSpawnState {
    s32 paused;
    u8 pad4[0x18];
    s32 reservedWord1C;
};
struct StaticObject {
    u8 state;
    s8 model;
    s8 pad2;
    s8 material;
    u16 id;
    CVector3 position;
    void *room;
    void *type;
    CVector3 velocity;
    CVector3 motionAngles;
    void *attached;
    s32 motionState;
    s32 motionIndex;
    f32 floorHeight;
    CVector3 floorDirection;
    s32 animationKey;
    s32 animation;
    s32 resource;
    s32 resourceSize;
    void *renderResource;
    char pad64[4];
    char matrices[4][0x40];
    s32 collisionState;
    f32 collisionScale;
    s32 collisionFlags;
    f32 angle;
    s32 angleState;
    char effect[24];
    f32 scale;
    f32 height;
    u16 flags;
    char pad19E[2];
    f32 scaleTime;
    f32 frameDelta;
    char lights[24];
    s32 scene;
    void *cached;
};

struct ActorSimpleInstanceSpawnModelEffect {
    u32 pad0[2];
    CVector3 position0;
    u32 pad14[2];
    CVector3 position1;
};
typedef struct ResourceObject23 {
    s8 pad0;
    s8 type;
    char pad2[0x50-2];
    s32 model;
    s32 loadedType;
    s32 resourceName;
    s32 resourceSize;
    void *blockNode;
#line 92
} ResourceObject23;
extern char g_simpleObjectModelResourceTagData;
extern char g_simpModelText[];
extern char g_simpModelsIndexText[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
