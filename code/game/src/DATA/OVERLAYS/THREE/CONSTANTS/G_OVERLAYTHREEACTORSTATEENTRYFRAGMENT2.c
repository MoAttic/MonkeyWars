#include "DATA/ACTION_CALLBACKS/BREAKABLE_HIT_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE210_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayThreeActorStateEntryFragment2, 4, 12)
".long 0x00000001,addrLow_Action_DeactivateBreakable,addrLow_Action_ResolveBreakableHit\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayThreeActorStateEntryFragment2[3] = {
    0x00000001, (unsigned int)addrLow_Action_DeactivateBreakable, (unsigned int)addrLow_Action_ResolveBreakableHit,
};
#endif
#line 8
#endif
