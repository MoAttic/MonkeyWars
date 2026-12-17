#include "DATA/COMMON/G_PICKUPWEAPONDEFINITIONS.H"

#include "COMMON/PICKUP_DEFINITIONS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_pickupWeaponDefinitions, 32, 120)
".long 0x800D71F0,0x0DB60BC4,0x00000000,0x00640001,addrLow_Pickup_ApplyAmmoEntryVariant4,0x800D71F4,0x0DB60BC5,0x00000000\n"
".long 0x00640001,addrLow_Pickup_ApplyAmmoEntryVariant4,0x800D71F8,0x0DAC0BC6,0x00000000,0x00320000,addrLow_Pickup_ApplyAmmoEntryVariant4,0x800D71FC\n"
".long 0x0DAC0BC7,0x00000000,0x00320000,addrLow_Pickup_ApplyAmmoEntryVariant4,0x800D7200,0x0DC00BC8,0x00000000,0x00050002\n"
".long addrLow_Pickup_ApplyAmmoEntryVariant4,0x800D7204,0x0DC00BC9,0x00000000,0x00050002,addrLow_Pickup_ApplyAmmoEntryVariant4\n"
N64C_ASM_DATA_END);
#else
#line 6
PickupWeaponRow g_pickupWeaponDefinitions[6] = {
    { 0x800D71F0, { 0x0BC4, 0x0DB6, 0x0000, 0x0000, 0x0001, 0x0064 }, (unsigned int)addrLow_Pickup_ApplyAmmoEntryVariant4 },
    { 0x800D71F4, { 0x0BC5, 0x0DB6, 0x0000, 0x0000, 0x0001, 0x0064 }, (unsigned int)addrLow_Pickup_ApplyAmmoEntryVariant4 },
    { 0x800D71F8, { 0x0BC6, 0x0DAC, 0x0000, 0x0000, 0x0000, 0x0032 }, (unsigned int)addrLow_Pickup_ApplyAmmoEntryVariant4 },
    { 0x800D71FC, { 0x0BC7, 0x0DAC, 0x0000, 0x0000, 0x0000, 0x0032 }, (unsigned int)addrLow_Pickup_ApplyAmmoEntryVariant4 },
    { 0x800D7200, { 0x0BC8, 0x0DC0, 0x0000, 0x0000, 0x0002, 0x0005 }, (unsigned int)addrLow_Pickup_ApplyAmmoEntryVariant4 },
    { 0x800D7204, { 0x0BC9, 0x0DC0, 0x0000, 0x0000, 0x0002, 0x0005 }, (unsigned int)addrLow_Pickup_ApplyAmmoEntryVariant4 },
};
#endif
#line 14
#endif
