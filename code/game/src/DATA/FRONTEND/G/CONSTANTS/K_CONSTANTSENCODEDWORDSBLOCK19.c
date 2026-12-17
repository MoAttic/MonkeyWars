#include "DATA/OVL1_G/WEAPON_UPDATE_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(k_ConstantsEncodedWordsBlock19, 4, 28)
".long 0x00000000,0x00000000,0x3F800000,0x3F800000,0x800CF5C0,g_weapon_ApplySideDependentYawEntry,g_weaponai_SettleSpinToThirdTurnEntry\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int k_ConstantsEncodedWordsBlock19[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF5C0, (unsigned int)g_weapon_ApplySideDependentYawEntry, (unsigned int)g_weaponai_SettleSpinToThirdTurnEntry,
};
#endif
#line 7
#endif
