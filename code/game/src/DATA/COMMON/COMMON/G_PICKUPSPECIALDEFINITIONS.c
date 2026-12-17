#include "DATA/COMMON/G_PICKUPSPECIALDEFINITIONS.H"

#include "COMMON/PICKUP_DEFINITIONS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_pickupSpecialDefinitions, 32, 48)
".long 0x800D70D4,0x0E0E0BD6,0x00000000,addrLow_Pickup_ApplySpecialPickupEntryVariant4,0x800D70D8,0x02C60BD7,0x00000000,addrLow_Pickup_ApplySpecialPickupEntryVariant4\n"
".long 0x800D70E4,0x0DCA0BD8,0x00000000,addrLow_Pickup_ApplySpecialPickupEntryVariant4\n"
N64C_ASM_DATA_END);
#else
#line 6
PickupSpecialRow g_pickupSpecialDefinitions[3] = {
    { 0x800D70D4, { 0x0BD6, 0x0E0E, 0x0000, 0x0000 }, (unsigned int)addrLow_Pickup_ApplySpecialPickupEntryVariant4 },
    { 0x800D70D8, { 0x0BD7, 0x02C6, 0x0000, 0x0000 }, (unsigned int)addrLow_Pickup_ApplySpecialPickupEntryVariant4 },
    { 0x800D70E4, { 0x0BD8, 0x0DCA, 0x0000, 0x0000 }, (unsigned int)addrLow_Pickup_ApplySpecialPickupEntryVariant4 },
};
#endif
#line 11
#endif
