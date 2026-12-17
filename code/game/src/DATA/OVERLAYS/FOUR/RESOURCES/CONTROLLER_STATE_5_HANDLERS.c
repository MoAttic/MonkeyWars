#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CED00_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState5HandlerWords, 4, 12)
".long 0x00000005,addrLow_Nav_InitCloseCombat,addrLow_Nav_UpdateCloseCombat\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_controllerState5HandlerWords[3] = {
    0x00000005, (unsigned int)addrLow_Nav_InitCloseCombat, (unsigned int)addrLow_Nav_UpdateCloseCombat,
};
#endif
#line 8
#endif
