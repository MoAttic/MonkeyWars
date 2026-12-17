#include "DATA/ACTION_CALLBACKS/ACTION_SETBREAKABLESTATE_ADDRESS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE104_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayThreeActorStateEntryFragment7, 4, 8)
".long 0x00000001,addrLow_Action_SetBreakableState\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayThreeActorStateEntryFragment7[2] = {
    0x00000001, (unsigned int)addrLow_Action_SetBreakableState,
};
#endif
#line 8
#endif
