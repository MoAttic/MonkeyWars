#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PLAYER_ACTION_AND_POSE_VIEWS_H
#define COMMON_PLAYER_ACTION_AND_POSE_VIEWS_H
struct SharedPlayer;
#ifndef PLAYER_ACTION_AND_POSE_DECLARATIONS_H
#define PLAYER_ACTION_AND_POSE_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

extern f32 Playerai_EvaluateCubicComplement(f32 curveInput);

extern s32 Playerai_IsSpeedAboveThreshold(struct SharedPlayer *actor);


struct WeaponChargeAmmunitionView;
struct WeaponChargeAmmunitionView {
    unsigned char padding_0[8];
    short ammunition;
};

struct Marker;
typedef struct Marker Marker;


extern void Playerai_ApplyRangedPitchToMatrix(void *matrix, void *player);

struct EntryPlayerHasLinkedWorldFlagSix;
struct EntryPlayerHasLinkedWorldFlagSix {
    char pad[0x52];
    u16 flags;
};



struct Object126;
typedef struct Object126 Object126;



extern int Playerai_IsStateFifteen(struct SharedPlayer *player);

extern float Playerai_SumActivePlayerDistances(void * roundContext, float * point);


extern float g_playerStateFifteenPitchOffset;

extern void Playerai_EmptyHandlerAfterInitializeStateBlendToZero_de(void);


extern float g_playerWeaponChargeBlendCutoff;

extern u8 Playerai_GetImpactSoundEnabled(s32 unused0, s32 actorType);


extern float g_playerForceMarkerBasisScale;



extern void Playerai_UpdateSequence74RunEndPose(void *);

extern float g_sceneMinimumActorHeight;

struct PlayerRangedPitchLimits;
typedef struct PlayerRangedPitchLimits PlayerRangedPitchLimits;

extern void Playerai_ResetPlayerWeaponLock(void *lockedPlayerState);

extern float g_playerOffsetMarkerScale;




extern void Playerai_InitializeStateBlendToZero(struct SharedPlayer *player);


struct PlayerRangedPitchLimits;
struct PlayerRangedPitchLimits {
    char pad0[0x18];
    s8 firstEventIndex;
    char pad18[0x19 - 0x18 - sizeof(s8)];
    s8 lastEventIndex;
    char pad19[0x1A - 0x19 - sizeof(s8)];
    s8 pitchDivisor;
};

struct PlayerRangedPitchEventView;
struct PlayerRangedPitchEventView {
    char pad0[0x4];
    s32 eventIndex;
    char pad4[0x8 - 0x4 - sizeof(s32)];
    void *actor;
#line 105
    char pad8[0x1C - 0x8 - sizeof(void *)];
#line 106
    void *pitchLimits;
#line 107
};

extern float g_playerForceMarkerTilt;








extern void Playerai_EmptyImpactSoundHook(void);

extern float g_playerCrouchClearanceBounds[2];

extern void Playerai_ClearPlayerWeaponLock(void *lockedPlayerState);

extern void Playerai_InitializeStateBlendTarget(struct SharedPlayer *player);


struct Marker;
struct Marker {
    char pad0[0xC];
    f32 scale;
    s16 x;
    s16 y;
    s16 z;
    s16 active;
};





extern float g_playerActionBlendMinimumRise;





extern float k_playerState15EffectValue;

extern s32 Playerai_IsStateThreeLowerAnimationGroup(struct SharedPlayer *player);

extern void Playerai_ApplyLinkedProjectileStatus(void * unused1, int unused2, int projectileEvent);

struct Object126;
struct Object126 {
    u8 pad0[0x1C];
    f32 x;
    u8 pad20[4];
    f32 y;
    u8 pad28[0x44];
    f32 angle;
};

extern void Playerai_OffsetActorForState15(SharedPlayer *actor, Object126 *positionedObject);




struct LinkedWorldFlagsView;
extern s32 Playerai_HasLinkedWorldFlagSix(struct LinkedWorldFlagsView *object);

extern float g_playerStateBlendTarget;



extern void Playerai_ReleaseMarkerSlot(void *unused0, s32 *markerSlot);



extern s32 Playerai_IsStateThreeUpperAnimationGroup(struct SharedPlayer *player);

struct PlayerRangedPitchEventView;
typedef struct PlayerRangedPitchEventView PlayerRangedPitchEventView;

extern void Playerai_UpdateActionTransitionBlend(struct SharedPlayer *actor);

extern float g_playerWeaponChargeBlendTarget;


extern void Playerai_UpdateWeaponEffectBlend(struct SharedPlayer *player);

#endif
#if defined(__has_include)
#endif
#endif
