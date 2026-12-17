#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef WEAPONS_PLAYERRECAT1450V1_H
#define WEAPONS_PLAYERRECAT1450V1_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
struct WeaponPlayerPermissionView;
typedef struct WeaponPlayerPermissionView WeaponPlayerPermissionView;

struct WeaponSwitchActionView;
struct WeaponSwitchActionView {
    char pad0[0x2C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr reservedPointerA;
#else
#line 12
    char * reservedPointerA;
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
    char pad2C[0x108 - 0x2C - sizeof(N64cGuestPtr)];
#else
#line 13
    char pad2C[0x108 - 0x2C - sizeof(char*)];
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr reservedPointerB;
#else
#line 14
    char * reservedPointerB;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    char pad108[GUEST_PAD(0x10C - 0x108 - sizeof(N64cGuestPtr))];
#else
#line 15
    char pad108[GUEST_PAD(0x10C - 0x108 - sizeof(char*))];
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr reservedPointerC;
#else
#line 16
    char * reservedPointerC;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    char pad10C[0x124 - 0x10C - sizeof(N64cGuestPtr)];
#else
#line 17
    char pad10C[0x124 - 0x10C - sizeof(char*)];
#endif
#line 18
    s32 reservedWordB;
    char pad124[0x128 - 0x124 - sizeof(s32)];
    s32 reservedWordC;
    char pad128[0x12C - 0x128 - sizeof(s32)];
    f32 reservedFloat;
    char pad12C[0x130 - 0x12C - sizeof(f32)];
    s32 reservedWordD;
    char pad130[0x138 - 0x130 - sizeof(s32)];
    s32 reservedWord;
    char pad138[0x13C - 0x138 - sizeof(s32)];
    s32 singleRoundFlag;
    char pad13C[0x144 - 0x13C - sizeof(s32)];
    s32 singleRoundFlagSecondary;
    char pad144[0x148 - 0x144 - sizeof(s32)];
    s32 reservedWordE;
    char pad148[0x14C - 0x148 - sizeof(s32)];
    s32 reservedWordF;
    char pad14C[0x150 - 0x14C - sizeof(s32)];
    s32 reservedWordG;
};

extern float g_weaponSpinClampedFeedback;

struct WeaponNormalFireActionView;
typedef struct WeaponNormalFireActionView WeaponNormalFireActionView;

extern float g_weaponFireInitialValue;

struct SourceWeaponApplyScaledSideYaw;
struct SourceWeaponApplyScaledSideYaw {
    char pad[0x294];
    float speed;
};
struct Event;
struct SourceWeaponApplyScaledSideYaw;
struct Event {
    int reservedWord;
    int side;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 56
    struct SourceWeaponApplyScaledSideYaw *source;
#endif
#line 57
};

extern float g_weaponSpinNegativeFeedbackLimit;

extern float g_weaponSpinPositiveOutputScale;

extern float g_weaponSpinPositiveFeedbackScale;



struct WeaponPlayerPermissionView;
struct WeaponPlayerPermissionView {
    char pad0[0x5D4];
    int character;
    char pad5D8[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr hud;
#else
#line 72
    void *hud;
#endif
#line 73
    char pad5E0[0x62E - 0x5E0];
    short weapon;
    char pad630[0x11D8 - 0x630];
    float shield;
    char pad11DC[0x1450 - 0x11DC];
    int isBot;
};

extern float g_chargedAlternateFirstMessageDuration;

extern float g_weaponTriggerStunThreshold;

extern void Weaponai_ApplyWeaponSwitch(void *part, void *body);



struct Event;
typedef struct Event Event;


struct WeaponSwitchActionView;
typedef struct WeaponSwitchActionView WeaponSwitchActionView;

extern s32 Weapon_IsSpecialSwitchGroup(s32 weaponId);

struct Shared_ActorView;
struct WeaponFireState;


extern float g_weaponEightChargeRateScale[2];



extern float g_weaponPermissionNoticeDuration;

extern float g_weaponSideYawSpeedScale;

struct WeaponNormalFireActionView;
struct WeaponNormalFireActionView {
    char pad0[0x64];
    f32 reservedFloat;
    char pad64[0x130 - 0x64 - sizeof(f32)];
    f32 reservedFloatB;
    char pad130[0x13C - 0x130 - sizeof(f32)];
    s32 fireRequestFlag;
};

extern s32 Weapon_IsPrimarySwitchGroup(s32 weaponId);

struct Dest;
struct Lookup;
extern void Weapon_DrawWeaponLookupModel(void *actor, struct Dest *weaponState, struct Lookup *lookup);

extern float g_chargedAlternateSecondMessageDuration;

extern void Weaponai_InitializeSwitchAndRequestIdle(void *actor, void *weaponFireState);


extern void YawMatrixLocal(void *, float);
extern void Playerai_StartPrimaryAttachedSound(struct Shared_ActorView *actor, s32 soundId);
extern void YawMatrixLocal(void *, f32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_PLAYERRECAT1450V1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_PLAYERRECAT1450V1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
