#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ANIMATIONTRIGGERDEFINITION_H
#define COMMON_ANIMATIONTRIGGERDEFINITION_H
#include <stddef.h>
struct LevelActor;
struct SharedPlayer;
#ifndef COMMON_ANIMATIONTRIGGERDEFINITION_BODY_H
#define COMMON_ANIMATIONTRIGGERDEFINITION_BODY_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
/* Animation-trigger definitions have delay bounds and signed animation IDs;
 * movement definitions instead carry event masks at these offsets. */
typedef struct AnimationTriggerDefinition {
    s32 flags;
    s32 enabled;
    s16 reserved8;
    s16 animation;
    f32 delayMinimum;
    f32 delayMaximum;
    s16 firstAnimation;
    s16 secondAnimation;
} AnimationTriggerDefinition;
typedef struct AnimationTriggerResource {
    s32 kind;
    u8 reserved4[0x10];
    AnimationTriggerDefinition trigger;
} AnimationTriggerResource;
_Static_assert(sizeof(AnimationTriggerResource) == 44, "animation trigger pack record");


extern unsigned int Device_GetHitStateBit(void *object);

extern void MovingAI_ChooseTriggerDelay(void *levelActor, void *actorMotionState);


struct ActionInfo;
struct ActionInfo {
    s32 flags;
    char pad4[4];
    s16 duration;
};

struct ActorTriggerRangeView;
typedef struct ActorTriggerRangeView ActorTriggerRangeView;

struct Damage;
typedef struct Damage Damage;

struct Cell;
typedef struct Cell Cell;



struct Damage;
struct Damage {
    s32 flags;
    u8 pad4[0x44];
    u8 model[4];
    u8 time[4];
    u8 threshold[4];
};

struct Health;
struct Health {
    u8 pad0[4];
    s32 health;
    s32 maxHealth;
    u8 padC[0x118];
    s32 model;
    s32 time;
};

struct Trigger;
extern void Device_EnableTriggerActor(struct Trigger *trigger);

extern void Action_RaiseMotionSpeed(void *unused, char *object, float value);

struct CallbackHolder;
typedef struct CallbackHolder CallbackHolder;

extern int DamageAI_GetActivationSound(void *owner);

struct Access_s32_40;
typedef struct Access_s32_40 Access_s32_40;

struct Hit;
struct Hit {
    u8 pad0[4];
    s32 damage;
    u8 pad8[4];
    u32 flags;
};

struct ActorTriggerRangeView;
struct ActorTriggerRangeView {
    char pad0[0xE6];
    signed char always;
    char padE7[0x100 - 0xE7];
    int flags;
    float range;
    short x;
    short y;
    short level;
    char pad10E[0x12C - 0x10E];
    short altLevel;
    char pad12E[0x134 - 0x12E];
    float altRange;
};


struct Damageable;
typedef struct Damageable Damageable;

struct ActorLinkCallbackEvent;
typedef struct ActorLinkCallbackEvent ActorLinkCallbackEvent;

struct BreakableHitContext;
struct BreakableHitStateView;
extern void DamageAI_ClearCollisionFlagsOnHit(struct LevelActor *breakableHitContext, struct BreakableHitStateView *hitState);





extern float k_spawnActionMaximumDelay;

extern void Device_DrawSpawnedModel(void *levelActor, void *spawnDispatchOwner, void *modelLookup);

extern void SpawnAI_InitializeActorDispatch(void *levelActor, void *actorMotionState);

extern float k_triggerDelayPercentScale;

struct Health;
typedef struct Health Health;








struct ActionInfo;
typedef struct ActionInfo ActionInfo;

struct CallbackHolder;
struct ActorLinkCallbackEvent;
struct CallbackHolder {
    char pad0[8];
    void *callback;
#line 162
};

struct ActorLinkCallbackEvent {
    char pad0[0x30];
    void *holder;
#line 167
};


struct Descriptor;
struct Descriptor {
    u8 pad0[0x14];
    Damage damage;
};
struct Damageable;
struct Descriptor;
struct Damageable {
    u8 pad0;
    u8 stage;
    u8 pad2[0x16];
    void *desc;
#line 182
};

extern void Device_ClearCollisionFlagsOnHit(void *levelActor, void *hitState);

struct Cell;
struct Cell {
    char pad0[0xCA];
    unsigned char pos;
    signed char open;
};

struct Access_s32_40;
struct Access_s32_40 {
    unsigned char padding_0[64];
    int field;
};
_Static_assert(sizeof(struct Access_s32_40) == 68, "pack record");

extern int Device_IsHitStateBitClear(struct Hit *hitRecord);

struct Hit;
typedef struct Hit Hit;

extern int DamageAI_GetDefinitionValue(void *object);




struct LevelActor;
extern void DamageAI_InitializeDispatch(struct LevelActor *source, void *dest);

extern int DamageAI_GetActivationMode(void *actor);

struct ActorActionDescriptor;
struct ActorActionDescriptor {
    char pad0[0x14];
    ActionInfo info;
};
_Static_assert(sizeof(struct ActorActionDescriptor) == 32, "pack record");
struct ActorActionDescriptor;


typedef struct {
    s16 hi;
    s16 id;
} Half5324;
typedef union {
    s32 whole;
    Half5324 half;
} Word5324;
typedef struct {
    char pad0[0x10];
    s32 sound; /* full descriptor +0x24 */
    char pad14[4];
    s32 activationMode;
    s32 spawnEffectKind;
    Word5324 soundIdWord;
    s32 primaryEffectMask;
    s32 secondaryEffectMask;
} Rec5324;
typedef struct {
    char pad0[0x14];
    Rec5324 r;
} Hold5324;
_Static_assert(sizeof(Hold5324) == 64, "pack record");
typedef union {
    CVector3 v;
    Triple t;
} Pos5324;
struct Shared_World;
extern void Rumble_SetActorStateBit(struct Shared_World *, void *, s32);
extern void Link_DispatchActorLinks(struct LevelActor *actor, s32 eventFlags, void *eventActor);
extern void Barrel_SpawnActorEffect(void *, s32, Triple, s32);
extern void Barrel_SpawnFlaggedEffects(struct SharedPlayer *, s32 *, s32, s32, s32);
struct RibbonWorld;
extern void Fx_RecycleOwnerParticles(struct RibbonWorld *, void *);

typedef struct {
    s16 hi;
    s16 id;
} Half54E0;
typedef union {
    s32 whole;
    Half54E0 half;
} Word54E0;
typedef struct {
    char pad0[0x10];
    s32 sound; /* +0x10: the sound of the earlier descriptor variant */
    char pad14[4];
    s32 activationModeAlt; /* +0x18: the activation mode of the earlier descriptor variant */
    s32 spawnEffectKindAlt; /* +0x1C */
    Word54E0 soundIdWordAlt; /* +0x20 */
    s32 primaryEffectMaskAlt; /* +0x24 */
    s32 secondaryEffectMaskAlt; /* +0x28 */
    s32 activationMode;
    s32 spawnEffectKind;
    Word54E0 soundIdWord;
    s32 primaryEffectMask;
    s32 secondaryEffectMask;
} Rec54E0;
_Static_assert(offsetof(Rec54E0, sound) == 0x10, "descriptor record");
_Static_assert(offsetof(Rec54E0, secondaryEffectMaskAlt) == 0x28, "descriptor record");
_Static_assert(offsetof(Rec54E0, activationMode) == 0x2C, "descriptor record");
typedef struct {
    char pad0[0x14];
    Rec54E0 r;
} Hold54E0;
_Static_assert(sizeof(Hold54E0) == 84, "pack record");
typedef union {
    CVector3 v;
    Triple t;
} Pos54E0;
typedef struct {
    char pad0[0x8];
    Pos54E0 pos;
    char pad14[0x4];
    void *holder;
#line 306
    char pad1C[0xE4];
    s32 flags;
} Obj54E0;

typedef struct { s16 id, weight; } SpawnChoice;
typedef struct { u32 flags; s32 kind; u8 unused8[0xC]; s16 id, selector; CVector3 velocity; s16 count; } SpawnDefinition;
typedef struct { u8 unused0[0x14]; SpawnDefinition spawn; } SpawnDispatchDefinition;
typedef struct SpawnDispatchActor {
    u8 unused0[8];
    Triple position;
    void *world;
    void *definition;
#line 315
    u8 unused1C[0x184]; s32 state; u8 unused1A4[0x148];
    void *next;
#line 317
} SpawnDispatchActor;
typedef struct {
    u8 unused0[8]; CVector3 position; void *world; void *definition;
#line 320
    CVector3 rotation; u8 unused28[0x34]; CQuatern motion; f32 scale;
} SpawnDispatchObject;
typedef struct {
    u8 unused0[0x2C];
    void *callbacks;
#line 325
    u8 unused30[0x108 - 0x30];
    void *update;
#line 327
    void *draw;
#line 328
    void *hit;
#line 329
    u8 unused114[0x10];
    s32 spawn, remaining;
} SpawnDispatchOwner;
typedef struct { u8 unused0[0x1D]; u8 enabled; } SpawnDispatchConfig;
extern s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 pickupType);
extern int Playerai_IsHealthBelowThreshold(struct SharedPlayer *object, s32 unused1);

#endif
#if defined(__has_include)
#endif
#endif
