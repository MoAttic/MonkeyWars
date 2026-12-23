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
/* The preset table of the achieve pack (preset pack section): 22 header bytes and one row of 20 presets of 42 bytes. */
_Static_assert(sizeof(struct PresetTable) == 862, "preset table record");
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
