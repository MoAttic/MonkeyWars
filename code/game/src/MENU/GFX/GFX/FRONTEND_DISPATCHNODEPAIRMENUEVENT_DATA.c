#include "DATA/OVL1_J/FRONTEND_DISPATCHNODEPAIRMENUEVENT_DATA.H"

/* 80408CB0_15.CPP */
#if defined(VERSION_EU)
unsigned char g_FrontendDispatchnodepairmenueventTrailingBytes[8] = { 0x00, 0x80, 0x88, 0x21, 0xAF, 0xB0, 0x00, 0x70 };
#endif

/* frontendDispatchnodepairmenueventEncodedWordsData.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5954_unclaimed_E65A8 */
unsigned int g_FrontendDispatchnodepairmenueventEncodedWords[2] = {
    0x000B0000, 0x00000011,
};

/* The node pair menu's (screen 33) handler rows. Each handler is a symbol, so the boot image stores a callback token for
   it: the create row (0xE06) once held the cartridge word 0x00439F10 as a bare number, which a 64-bit build resolved to no
   function, and Results' switch to the node pair menu jumped to address 0. */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_menuEventHandlers4_us_rev1, 4, 48)
".long 0x00000E06,0x00000021,g_frontend_WrapNodePairEntry,0x00000002,0x00000021,g_frontend_CancelNodePairMenuEntry,0x00000001,0x00000021\n"
".long g_frontend_UpdateTimedTransitionEntry,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 15
unsigned int g_menuEventHandlers4_us_rev1[12] = {
    0x00000E06, 0x00000021, (unsigned int)g_frontend_WrapNodePairEntry, 0x00000002, 0x00000021, (unsigned int)g_frontend_CancelNodePairMenuEntry, 0x00000001, 0x00000021,
    (unsigned int)g_frontend_UpdateTimedTransitionEntry, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 19
#endif
