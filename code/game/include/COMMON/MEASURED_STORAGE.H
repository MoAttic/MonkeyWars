#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MEASURED_STORAGE_H
#define COMMON_MEASURED_STORAGE_H
#include "TYPES.H"

/* Shared storage-access views. Each describes one measured field, not an object stride. */
#if __SIZEOF_POINTER__ > 4
struct ItemValueBindingView { unsigned char padding[20]; N64cGuestPtr value; };
#else
#line 6
struct ItemValueBindingView { unsigned char padding[20]; void * value; };
#endif
#line 7
struct RegionFreeBlockSizeView { unsigned char padding[20]; s32 value; };
struct WorldResourceKeyView { unsigned char padding[12]; s32 value; };
struct RegionAllocatedBlockSizeView { unsigned char padding[16]; s32 value; };
#if __SIZEOF_POINTER__ > 4
struct WorldResourceHandleView { unsigned char padding[20]; N64cGuestPtr value; };
#else
#line 10
struct WorldResourceHandleView { unsigned char padding[20]; void * * value; };
#endif
#line 11
struct PlayerWeaponClassView { unsigned char padding[1582]; s16 value; };
#if __SIZEOF_POINTER__ > 4
struct WeaponActorStateView { unsigned char padding[472]; N64cGuestPtr value; };
#else
#line 12
struct WeaponActorStateView { unsigned char padding[472]; void * value; };
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
struct PlayerHeldWeaponView { unsigned char padding[1688]; N64cGuestPtr value; };
#else
#line 13
struct PlayerHeldWeaponView { unsigned char padding[1688]; void * value; };
#endif
#line 14
struct WeaponSpinRateView { unsigned char padding[360]; f32 value; };
struct WeaponAttackPhaseView { unsigned char padding[316]; s32 value; };
struct CollisionPlaneEnabledView { unsigned char padding[8]; s32 value; };
struct CollisionPlaneNormalXView { unsigned char padding[72]; f32 value; };
struct CollisionPlaneNormalZView { unsigned char padding[80]; f32 value; };
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEASURED_STORAGE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEASURED_STORAGE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
