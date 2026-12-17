#include "DATA/WEAPON_SPIN_CALLBACKS/WEAPON_NO_OPERATION_CALLBACK_ADDRESS_US_REV1.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_weaponSlot3BehaviorUsRev1, 4, 28)
".long 0x00000000,0x00000000,0x3F800000,0x3F800000,0x800CF660,0x00000000,g_weaponNoOperationCallbackAddressUsRev1\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_weaponSlot3BehaviorUsRev1[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF660, 0x00000000, (unsigned int)g_weaponNoOperationCallbackAddressUsRev1,
};
#endif
#line 7
#endif
