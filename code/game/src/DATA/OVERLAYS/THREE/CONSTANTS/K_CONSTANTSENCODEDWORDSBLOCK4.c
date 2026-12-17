#include "DATA/ACTION_CALLBACKS/ACTION_HANDLER_ADDRESSES.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(k_ConstantsEncodedWordsBlock4, 4, 92)
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,addrLow_Action_SetEnterHandler\n"
".long addrLow_Action_ToggleActorState,0x00000000,0x00000000,addrLow_Action_RequestInactiveState,addrLow_Action_EnableTriggerActor,addrLow_Action_RequestActiveState,addrLow_Action_DisableTriggerActor,0x00000000\n"
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int k_ConstantsEncodedWordsBlock4[23] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)addrLow_Action_SetEnterHandler,
    (unsigned int)addrLow_Action_ToggleActorState, 0x00000000, 0x00000000, (unsigned int)addrLow_Action_RequestInactiveState, (unsigned int)addrLow_Action_EnableTriggerActor, (unsigned int)addrLow_Action_RequestActiveState, (unsigned int)addrLow_Action_DisableTriggerActor, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 9
#endif
