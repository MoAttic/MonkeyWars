#include "DATA/WEAPON_EVENT_TRANSLATION/ADDRLOW_WEAPON_TRANSLATEEVENTSIXBYPITCH.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_OverlaysSevenConstantsRetainedPointerWords1, 4, 28)
".long 0x00000000,0x00000000,0x3F800000,0x3F800000,0x800CF9E4,addrLow_Weapon_TranslateEventSixByPitch,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_OverlaysSevenConstantsRetainedPointerWords1[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF9E4, (unsigned int)addrLow_Weapon_TranslateEventSixByPitch, 0x00000000,
};
#endif
#line 7
#endif
