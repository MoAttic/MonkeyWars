#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState8HandlerWords, 4, 12)
".long 0x00000008,addrLow_Nav_ResetObjectArrivalChase,addrLow_Nav_UpdateObjectArrivalChase\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_controllerState8HandlerWords[3] = {
    0x00000008, (unsigned int)addrLow_Nav_ResetObjectArrivalChase, (unsigned int)addrLow_Nav_UpdateObjectArrivalChase,
};
#endif
#line 7
#endif
