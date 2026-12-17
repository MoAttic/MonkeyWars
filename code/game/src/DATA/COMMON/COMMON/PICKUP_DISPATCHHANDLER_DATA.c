#include "DATA/COMMON/PICKUP_DISPATCHHANDLER_DATA.H"

#include "COMMON/PICKUP_DEFINITIONS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_pickupLifeDefinitionWords, 32, 40)
".long 0x00000000,0x000106A9,0x00000000,0x00000001,addrLow_Pickup_ApplyLifePoints,0x00000000,0x000106AA,0x00000000\n"
".long 0x0000000A,addrLow_Pickup_ApplyLifePoints\n"
N64C_ASM_DATA_END);
#else
#line 6
PickupWeaponRow g_pickupLifeDefinitionWords[2] = {
    { 0x00000000, { 0x06A9, 0x0001, 0x0000, 0x0000, 0x0001, 0x0000 }, (unsigned int)addrLow_Pickup_ApplyLifePoints },
    { 0x00000000, { 0x06AA, 0x0001, 0x0000, 0x0000, 0x000A, 0x0000 }, (unsigned int)addrLow_Pickup_ApplyLifePoints },
};
#endif
#line 10
#endif
