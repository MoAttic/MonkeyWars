#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CDA3C_unclaimed_CE6E0_unclaimed_CE750_unclaimed_CEBCC_unclaimed_CEC6C_unclaimed_CEC8C_unclaimed_CECAC_unclaimed_CECCC_unclaimed_CECEC_unclaimed_CED0C_unclaimed_CED2C_unclaimed_CED4C_unclaimed_CED6C_unclaimed_CED8C_unclaimed_CEDAC_unclaimed_CEDCC */
unsigned int g_controllerState11TrailerWords[5] = {
    0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
};

#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState12HandlerWords, 4, 12)
".long 0x0000000C,addrLow_Nav_InitNearbyUnrestrictedGoal,addrLow_Nav_SeekNearbyUnrestrictedGoal\n"
N64C_ASM_DATA_END);
#else
#line 9
unsigned int g_controllerState12HandlerWords[3] = {
    0x0000000C, (unsigned int)addrLow_Nav_InitNearbyUnrestrictedGoal, (unsigned int)addrLow_Nav_SeekNearbyUnrestrictedGoal,
};
#endif
#line 12
#endif
