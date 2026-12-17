#include "DATA/ACTION_CALLBACKS/ACTOR_MOTION_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE124_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayThreeActorStateEntryFragment8, 4, 12)
".long 0x00000002,addrLow_Actionai_SetDrawHandler,addrLow_Actionai_ClearMotionFlags\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayThreeActorStateEntryFragment8[3] = {
    0x00000002, (unsigned int)addrLow_Actionai_SetDrawHandler, (unsigned int)addrLow_Actionai_ClearMotionFlags,
};
#endif
#line 8
#endif
