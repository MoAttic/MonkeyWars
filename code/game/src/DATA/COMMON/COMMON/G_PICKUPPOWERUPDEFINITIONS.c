#include "DATA/COMMON/G_PICKUPPOWERUPDEFINITIONS.H"

#include "COMMON/PICKUP_DATA_ROWS.H"

#if defined(VERSION_US_REV1)
#line 6
PickupPowerupData g_pickupPowerupDefinitions[4] = {
    { 0x800D7134, { 0x084B, 0x0E0C, 0xFFFF, 0x0000, 0x0012, 0x0003, 0x0001, 0x0000 }, (uintptr_t)Pickup_HandlePowerWeaponPickup },
    { 0x800D7138, { 0x084C, 0x0E0C, 0xFFFF, 0x0000, 0x0013, 0x0004, 0x0003, 0x0000 }, (uintptr_t)Pickup_HandlePowerWeaponPickup },
    { 0x800D713C, { 0x084D, 0x0E0C, 0xFFFF, 0x0000, 0x0014, 0x0006, 0x0001, 0x0000 }, (uintptr_t)Pickup_HandlePowerWeaponPickup },
    { 0x800D7144, { 0x084F, 0x0E0C, 0xFFFF, 0x0000, 0x0015, 0x0005, 0x0001, 0x0000 }, (uintptr_t)Pickup_HandlePowerWeaponPickup },
};
#line 12
#endif
