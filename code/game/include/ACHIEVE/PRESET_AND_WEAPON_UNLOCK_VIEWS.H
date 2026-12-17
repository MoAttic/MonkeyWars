#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef ACHIEVE_PRESET_AND_WEAPON_UNLOCK_VIEWS_H
#define ACHIEVE_PRESET_AND_WEAPON_UNLOCK_VIEWS_H
#include "TYPES.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/ITEMRECAT20V1.H"
struct PresetTable {
    char pad0[0x16];
    PresetRow rows[1];
};
struct WeaponUnlockPlayerView {
    char p[24];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr model;
#else
#line 12
    WeaponUnlockModelView *model;
#endif
#line 13
    char p2[1468];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr profile;
#else
#line 14
    struct WeaponUnlockProfileView *profile;
#endif
#line 15
    char p3[38];
    InventorySlot slots[8];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ACHIEVE_PRESET_AND_WEAPON_UNLOCK_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ACHIEVE_PRESET_AND_WEAPON_UNLOCK_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
