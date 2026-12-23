#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT30_H
#define COMMON_OBJRECAT30_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
struct Trigger;


struct ActorModelIndexView;
typedef struct ActorModelIndexView ActorModelIndexView;

extern float k_breakableDamageScale;










struct BreakableHitStateView;
struct BreakableHitStateView {
    char pad0[0xCA];
    s8 team;
    char padCA[0xCB - 0xCA - sizeof(s8)];
    s8 active;
};

struct Dest;


struct LevelActor;

extern float k_actionMotionThreshold;






struct BreakableHitStateView;
typedef struct BreakableHitStateView BreakableHitStateView;


struct TurretTargetVisibilityView;
typedef struct TurretTargetVisibilityView TurretTargetVisibilityView;




struct TurretTargetVisibilityView;
struct TurretTargetVisibilityView {
    char pad0[0x130];
    CVector3 aim;
};


struct LevelActor;




struct FadedActorRenderView;
struct ActionFadeInput;
struct Lookup;

/* Definition fields used by breakable-actor flag setup. */
typedef struct BreakableDefinition {
    u8 reserved0[0x14];
    s32 flags;
    u8 reserved18[8];
    s16 triggerValue; /* 0x20: kind-10 state callback result */
    u8 reserved22[6];
    s16 health; /* 0x28 */
} BreakableDefinition;
_Static_assert(sizeof(BreakableDefinition) == 44, "pack record");
#if defined(__has_include)
#endif
#endif
