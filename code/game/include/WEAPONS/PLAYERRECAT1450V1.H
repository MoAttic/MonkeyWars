#include "PORT/PTR_OPS.H"
#line 1
#ifndef WEAPONS_PLAYERRECAT1450V1_H
#define WEAPONS_PLAYERRECAT1450V1_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
extern float g_weaponSpinClampedFeedback;

extern float g_weaponFireInitialValue;

struct LevelActor;
struct Event;
struct Event {
    int reservedWord;
    int side;
    struct LevelActor *source; /* the weapon actor */
#line 57
};

extern float g_weaponSpinNegativeFeedbackLimit;

extern float g_weaponSpinPositiveOutputScale;

extern float g_weaponSpinPositiveFeedbackScale;



extern float g_chargedAlternateFirstMessageDuration;

extern float g_weaponTriggerStunThreshold;

extern void Weaponai_ApplyWeaponSwitch(void *part, void *body);



struct Event;
typedef struct Event Event;


extern s32 Weapon_IsSpecialSwitchGroup(s32 weaponId);

struct SharedPlayer;


extern float g_weaponEightChargeRateScale[2];



extern float g_weaponPermissionNoticeDuration;

extern float g_weaponSideYawSpeedScale;

extern s32 Weapon_IsPrimarySwitchGroup(s32 weaponId);

struct Dest;
struct Lookup;
extern void Weapon_DrawWeaponLookupModel(struct LevelActor *levelActor,
                                         struct Dest *behavior,
                                         struct ActorRenderSettings *settings);

extern float g_chargedAlternateSecondMessageDuration;

extern void Weaponai_InitializeSwitchAndRequestIdle(void *actor, void *weaponFireState);


extern void YawMatrixLocal(void *, float);
extern void Playerai_StartPrimaryAttachedSound(struct SharedPlayer *actor, s32 soundId);
extern void YawMatrixLocal(void *, f32);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
