#include "PORT/PTR_OPS.H"
#line 1
#ifndef WORLD_STATIC_MODEL_INSTANCE_VIEWS_H
#define WORLD_STATIC_MODEL_INSTANCE_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MANAGER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
struct StaticObject {
    u8 state;
    s8 model;
    s8 carried; /* of a spawned pickup: the TrialsItem it adds to the bag of a climb plus one, 0 for a plain one */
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
    char matrices[4][0x40];
    s32 collisionState;
    f32 collisionScale;
    s32 collisionFlags;
    f32 angle;
    s32 angleState;
    union {
        Box bounds;
        char effect[24]; /* BARREL_SPAWNACTOREFFECT_DATA.c still reads the bounds as bytes */
    };
    f32 scale;
    f32 height;
    u16 flags;
    u16 levelIndex; /* the instance's bit index in the level's instance mask */
    f32 scaleTime;
    f32 frameDelta;
    union {
        Shared_ParticleLighting particleLights;
        char lights[24]; /* SIMPLE_DRAWCACHEDMODEL.c and GAMEFLOW.c still read the lighting as bytes */
    };
    s32 scene;
};

extern char g_simpleObjectModelResourceTagData;
extern char g_simpModelText[];
extern char g_simpModelsIndexText[];

/* The instance section 1 of a sector's model pack as the loader builds it in memory. */
typedef struct SceneStaticSection {
    s32 kind;
    s32 count;
    struct StaticObject statics[];
} SceneStaticSection;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
