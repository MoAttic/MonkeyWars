#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_RANGENODE_H
#define RENDER_RANGENODE_H
struct CAnimPool;
#ifndef RENDER_RANGENODE_DECLARATIONS_H
#define RENDER_RANGENODE_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJRECAT5F14.H"
struct SceneEffect;

extern float k_teamClipFlagFortyScale;

struct Limit;
typedef struct Limit Limit;

extern void Events_IgnoreEvent(int unusedActor, int unusedEvent, int unusedValue, int unusedContext, ...);

struct EventCounterParameters;
typedef struct EventCounterParameters EventCounterParameters;

extern void Events_IncrementNearbyPlayerCounter(void *actor, void *player, s32 event, CVector3 unusedPosition, ContactEffectStyle blastParamsBits);

struct ParamsEventsStartActorEmitter;
struct ParamsEventsStartActorEmitter {
    s32 value;
    s16 angle;
    u8 scale;
    u8 pad;
};

extern float k_eventUpperHeightRange;

extern float k_eventLowerHeightRange;

extern float k_teamClipFlagTwentyScale;



struct EventCounterParameters;
struct EventCounterParameters {
    s16 halfBeforeValue;
    s16 value;
    s32 team;
};

extern void Events_SetActorEventBit(void *sourceActor, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle params);

struct Kind;
struct Kind {
    s32 value;
    u8 pad4[0xA];
    s8 team;
};
_Static_assert(sizeof(struct Kind) == 16, "pack record");
struct Kind;

extern float g_dynamicLightFalloffUnit;

struct ParamsEventsStartActorEmitter;
typedef struct ParamsEventsStartActorEmitter ParamsEventsStartActorEmitter;



extern float g_dynamicLightDirectionScale;

extern void Events_ClearActorEventBit(void *actor, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle params);

extern void Events_SetActorEffectMode(void *actor, void *unusedTarget, s32 unusedKind, CVector3 unusedPosition, ContactEffectStyle blastParams);

typedef CVector3 Vec3f;
extern struct SceneEffect *Animpool_SpawnAnimationObject(struct CAnimPool *scene, s32 variant, s32 owner, CVector3 position, f32 scale, CVector3 direction,
                      CVector3 color, s32 *ref);

#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
