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




extern void Playerai_ApplyRangedPitchToMatrix(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);



struct LevelActor;



extern int Playerai_IsStateFifteen(struct SharedPlayer *player);

extern float Playerai_SumActivePlayerDistances(void * roundContext, float * point);


extern float g_playerStateFifteenPitchOffset;

extern void Playerai_EmptyHandlerAfterInitializeStateBlendToZero_de(void);


extern float g_playerWeaponChargeBlendCutoff;

extern u8 Playerai_GetImpactSoundEnabled(s32 unused0, s32 actorType);


extern float g_playerForceMarkerBasisScale;



extern void Playerai_UpdateSequence74RunEndPose(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);


struct PlayerRangedPitchLimits;
typedef struct PlayerRangedPitchLimits PlayerRangedPitchLimits;

extern void Playerai_ResetPlayerWeaponLock(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);

extern float g_playerOffsetMarkerScale;




extern void Playerai_InitializeStateBlendToZero(struct SharedPlayer *player);


struct PlayerRangedPitchLimits;
struct PlayerRangedPitchLimits {
    char pad0[0x18];
    s8 firstEventIndex;
    s8 lastEventIndex;
    s8 pitchDivisor;
};
/* The ranged pitch limits of a weapon animation (animation pack section): 24 + 3 = 27 bytes. */
_Static_assert(sizeof(struct PlayerRangedPitchLimits) == 27, "ranged pitch limits record");

extern float g_playerForceMarkerTilt;








extern void Playerai_EmptyImpactSoundHook(void);

extern float g_playerCrouchClearanceBounds[2];

extern void Playerai_ClearPlayerWeaponLock(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);

extern void Playerai_InitializeStateBlendTarget(struct SharedPlayer *player);







extern float g_playerActionBlendMinimumRise;





extern float k_playerState15EffectValue;

extern s32 Playerai_IsStateThreeLowerAnimationGroup(struct SharedPlayer *player);

extern void Playerai_ApplyLinkedProjectileStatus(struct LevelActor *levelActor, struct Dest *behavior, void *contact);


extern void Playerai_OffsetActorForState15(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor);




extern s32 Playerai_HasLinkedWorldFlagSix(struct LevelActor *object);

extern float g_playerStateBlendTarget;



extern void Playerai_ReleaseMarkerSlot(void *unused0, void **markerSlot);



extern s32 Playerai_IsStateThreeUpperAnimationGroup(struct SharedPlayer *player);

extern void Playerai_UpdateActionTransitionBlend(struct SharedPlayer *actor, f32 frameStep);

extern float g_playerWeaponChargeBlendTarget;



#endif
#if defined(__has_include)
#endif
#endif
