#include "PORT/PTR_OPS.H"
#line 1
#ifndef SOUND_TRIPLERECAT8_H
#define SOUND_TRIPLERECAT8_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ActorSurfaceSampleVector;
typedef struct ActorSurfaceSampleVector ActorSurfaceSampleVector;


extern void *InstHdr_GetTypeOneItemValue(void *actorStorage);




struct LevelActor;
extern int InstHdr_IsDefinitionKindOne(struct LevelActor *actor);

struct ActorSurfaceSampleVector;
struct ActorSurfaceSampleVector {
    f32 a;
    s32 b;
    f32 c;
};

struct StateFlags;

extern s32 InstHdr_IsActorControllerActive(char *actor);

extern float g_defaultActorShadowRadius;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
