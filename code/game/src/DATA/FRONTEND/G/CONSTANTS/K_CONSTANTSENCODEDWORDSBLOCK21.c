#include "DATA/OVL1_G/WEAPON_ACTION_FIVE_SPIN_ADDRESS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(k_ConstantsEncodedWordsBlock21, 4, 28)
".long 0x00000000,0x00000000,0x3F800000,0x3F800000,0x800CF3B8,0x00000000,g_weapon_EaseSpinForActionFiveEntry\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int k_ConstantsEncodedWordsBlock21[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF3B8, 0x00000000, (unsigned int)g_weapon_EaseSpinForActionFiveEntry,
};
#endif
#line 7
#endif
