#include "DATA/WEAPON_SPIN_CALLBACKS/WEAPON_SPIN_AND_SIDE_YAW_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_weaponSlot8BehaviorUsRev1, 4, 28)
".long 0x00000000,0x00000000,0x3F800000,0x3F800000,0x800CF51C,g_Weapon_ApplyScaledSideYawAddress,g_Weaponai_DecaySpinAndActivateEffectAddress\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_weaponSlot8BehaviorUsRev1[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF51C, (unsigned int)g_Weapon_ApplyScaledSideYawAddress, (unsigned int)g_Weaponai_DecaySpinAndActivateEffectAddress,
};
#endif
#line 7
#endif
