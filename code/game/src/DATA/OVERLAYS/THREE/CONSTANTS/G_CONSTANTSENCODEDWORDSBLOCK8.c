#include "DATA/ACTION_CALLBACKS/DAMAGEAI_GETACTIVATIONSOUND.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ConstantsEncodedWordsBlock8, 4, 8)
".long 0x801043D8,addrLow_DamageAI_GetActivationSound\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ConstantsEncodedWordsBlock8[2] = {
    0x801043D8, (unsigned int)addrLow_DamageAI_GetActivationSound,
};
#endif
#line 8
#endif
