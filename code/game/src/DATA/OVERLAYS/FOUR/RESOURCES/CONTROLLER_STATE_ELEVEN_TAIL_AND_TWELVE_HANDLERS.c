#include <stdint.h>
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CDA3C_unclaimed_CE6E0_unclaimed_CE750_unclaimed_CEBCC_unclaimed_CEC6C_unclaimed_CEC8C_unclaimed_CECAC_unclaimed_CECCC_unclaimed_CECEC_unclaimed_CED0C_unclaimed_CED2C_unclaimed_CED4C_unclaimed_CED6C_unclaimed_CED8C_unclaimed_CEDAC_unclaimed_CEDCC */
unsigned int g_controllerState11TrailerWords[5] = {
    0x00000000, 0x00000000, 0x3F800000, 0x00000005, 0x00000000,
};

#line 9
uintptr_t g_controllerState12HandlerWords[3] = {
    0x0000000C, (uintptr_t)Nav_InitNearbyUnrestrictedGoal, (uintptr_t)Nav_SeekNearbyUnrestrictedGoal,
};
#line 12
#endif
