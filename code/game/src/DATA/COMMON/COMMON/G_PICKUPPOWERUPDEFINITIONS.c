#include "DATA/COMMON/G_PICKUPPOWERUPDEFINITIONS.H"

#include "COMMON/PICKUP_DEFINITIONS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_pickupPowerupDefinitions, 32, 96)
".long 0x800D7134,0x0E0C084B,0x0000FFFF,0x00030012,0x00000001,Pickup_HandlePowerWeaponPickup_Address,0x800D7138,0x0E0C084C\n"
".long 0x0000FFFF,0x00040013,0x00000003,Pickup_HandlePowerWeaponPickup_Address,0x800D713C,0x0E0C084D,0x0000FFFF,0x00060014\n"
".long 0x00000001,Pickup_HandlePowerWeaponPickup_Address,0x800D7144,0x0E0C084F,0x0000FFFF,0x00050015,0x00000001,Pickup_HandlePowerWeaponPickup_Address\n"
N64C_ASM_DATA_END);
#else
#line 6
PickupPowerupRow g_pickupPowerupDefinitions[4] = {
    { 0x800D7134, { 0x084B, 0x0E0C, 0xFFFF, 0x0000, 0x0012, 0x0003, 0x0001, 0x0000 }, (unsigned int)Pickup_HandlePowerWeaponPickup_Address },
    { 0x800D7138, { 0x084C, 0x0E0C, 0xFFFF, 0x0000, 0x0013, 0x0004, 0x0003, 0x0000 }, (unsigned int)Pickup_HandlePowerWeaponPickup_Address },
    { 0x800D713C, { 0x084D, 0x0E0C, 0xFFFF, 0x0000, 0x0014, 0x0006, 0x0001, 0x0000 }, (unsigned int)Pickup_HandlePowerWeaponPickup_Address },
    { 0x800D7144, { 0x084F, 0x0E0C, 0xFFFF, 0x0000, 0x0015, 0x0005, 0x0001, 0x0000 }, (unsigned int)Pickup_HandlePowerWeaponPickup_Address },
};
#endif
#line 12
#endif
