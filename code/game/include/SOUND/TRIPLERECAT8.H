#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value;
#else
#line 16
    void *value;
#endif
#line 17
    unsigned flags;
};

extern int InstHdr_GetTypeOneItemValue(void *actorStorage);


struct ActorSurfaceHeightView;
struct ActorSurfaceHeightView {
    unsigned char padding_0[12];
    f32 surfaceBaseHeight;
    unsigned char padding_10[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr groundTriangle;
#else
#line 28
    void *groundTriangle;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr key;
#else
#line 46
    struct StateFlags *key;
#endif
#line 47
};

extern s32 InstHdr_IsActorControllerActive(char *actor);

extern float g_defaultActorShadowRadius;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SOUND_TRIPLERECAT8_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SOUND_TRIPLERECAT8_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
