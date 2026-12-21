#include "PORT/PTR_OPS.H"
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
    void *model;
#line 13
    char p2[1468];
    void *profile;
#line 15
    char p3[38];
    InventorySlot slots[8];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
