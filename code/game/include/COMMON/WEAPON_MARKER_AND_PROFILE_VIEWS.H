#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_WEAPON_MARKER_AND_PROFILE_VIEWS_H
#define COMMON_WEAPON_MARKER_AND_PROFILE_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
union PlayerProfileOwnerReference;
union PlayerProfileOwnerReference {
    s32 v0;
    void *v1;
#line 42
};

union PlayerProfileOwnerReference;
typedef union PlayerProfileOwnerReference PlayerProfileOwnerReference;



extern float g_weaponChargeCooldownLimit;

extern float g_alternateAmmoFirstMessageDuration;

struct ObjectWeaponsNextAvailableWeapon;
typedef struct ObjectWeaponsNextAvailableWeapon ObjectWeaponsNextAvailableWeapon;

extern int g_weaponHandMirrorX;


extern float g_weaponMarkerDeltaScale;


extern void Weaponai_InitializeSwitchForSingleRound(void *actor, struct Dest *fireState);


struct ObjectWeaponsNextAvailableWeapon;
struct ObjectWeaponsNextAvailableWeapon {
    s8 pad603[0x603];
    s8 values[43];
    s16 selected;
};






extern float g_ammoCostSecondMessageDuration;

extern float g_alternateAmmoSecondMessageDuration;

extern float g_weaponSecondAlternateChargeScale;



extern float g_weaponAlternateFireDelayLimit;

extern float g_weaponAlternateStunLimit;
extern float g_weaponFirstAlternateChargeScale;
extern float g_weaponAlternateChargeCueInterval;




extern float g_weaponChargeSpinScale;



extern int g_weaponHandMirrorZ;





extern int g_weaponHandMirrorY;




extern float g_ammoCostFirstMessageDuration;



typedef struct MarkerNode { u8 pad0[0x1214]; s32 active; u8 pad1218[0x264]; s32 extra; u32 matrices[4][16], extraMatrices[4][16]; } MarkerNode;
typedef struct MarkerActor { u8 pad0[0x1D8]; void *node; } MarkerActor;
#line 176
extern s32 g_lightingBufferIndex;
extern struct UnitVtx g_weaponRedMarkerVertices[];
extern void Fx_DrawRedParticleQuad(const void *);

extern s32 Weapon_IsSecondarySwitchGroup(s32);

extern s32 Weaponai_CanStartFiring(void *, void *);


extern void Playerai_EndHeldAlternateFire(void *actor);
#if defined(__has_include)
#endif
#endif
