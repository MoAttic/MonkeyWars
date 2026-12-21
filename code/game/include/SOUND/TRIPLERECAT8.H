#include "PORT/PTR_OPS.H"
#line 1
#ifndef SOUND_TRIPLERECAT8_H
#define SOUND_TRIPLERECAT8_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ActorSurfaceSampleVector;
typedef struct ActorSurfaceSampleVector ActorSurfaceSampleVector;

struct ActorSurfaceHeightView;
typedef struct ActorSurfaceHeightView ActorSurfaceHeightView;

struct InstanceItemValueView;
struct InstanceItemValueView {
    unsigned char kind;
    char pad[0x33];
    void *value;
#line 17
    unsigned flags;
};

extern int InstHdr_GetTypeOneItemValue(void *actorStorage);


struct ActorSurfaceHeightView;
struct ActorSurfaceHeightView {
    unsigned char padding_0[12];
    f32 surfaceBaseHeight;
    unsigned char padding_10[4];
    void *groundTriangle;
#line 29
};


struct LevelActor;
extern int InstHdr_IsDefinitionKindOne(struct LevelActor *actor);

struct ActorSurfaceSampleVector;
struct ActorSurfaceSampleVector {
    f32 a;
    s32 b;
    f32 c;
};

struct ActorSurfaceKeyView;
struct StateFlags;
struct ActorSurfaceKeyView {
    char pad[0x14];
    void *key;
#line 47
};

extern s32 InstHdr_IsActorControllerActive(char *actor);

extern float g_defaultActorShadowRadius;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
