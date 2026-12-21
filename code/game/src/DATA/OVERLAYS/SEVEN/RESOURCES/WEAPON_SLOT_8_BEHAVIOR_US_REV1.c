#include <stdint.h>
#include "DATA/WEAPON_SPIN_CALLBACKS/WEAPON_SPIN_AND_SIDE_YAW_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
#line 4
uintptr_t g_weaponSlot8BehaviorUsRev1[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF51C, (uintptr_t)g_Weapon_ApplyScaledSideYawAddress, (uintptr_t)g_Weaponai_DecaySpinAndActivateEffectAddress,
};
#line 7
#endif
