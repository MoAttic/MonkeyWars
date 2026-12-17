#include "DATA/ACTION_CALLBACKS/ACTION_ACTIVATE_ROM_ENTRY.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE1F0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayThreeActorStateEntryFragment1, 4, 8)
".long 0x00000000,addrLow_Action_ActivateActorAndClearMotion\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayThreeActorStateEntryFragment1[2] = {
    0x00000000, (unsigned int)addrLow_Action_ActivateActorAndClearMotion,
};
#endif
#line 8
#endif
