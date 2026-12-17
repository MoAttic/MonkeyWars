#include "DATA/ACTION_CALLBACKS/ADDRLOW_ACTION_UPDATEBREAKABLEHIT.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ConstantsEncodedWordsBlock16, 4, 12)
".long addrLow_Action_UpdateBreakableHit,0x801044F8,0x00005212\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_ConstantsEncodedWordsBlock16[3] = {
    (unsigned int)addrLow_Action_UpdateBreakableHit, 0x801044F8, 0x00005212,
};
#endif
#line 7
#endif
