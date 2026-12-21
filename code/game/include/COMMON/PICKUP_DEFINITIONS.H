#ifndef COMMON_PICKUP_DEFINITIONS_H
#define COMMON_PICKUP_DEFINITIONS_H

typedef struct PickupPowerupRow {
    unsigned int w0;
    unsigned short h1[8];
    unsigned int w2;
} PickupPowerupRow;

typedef struct PickupWeaponRow {
    unsigned int w0;
    unsigned short h1[6];
    unsigned int w2;
} PickupWeaponRow;

typedef struct PickupHealthRow {
    unsigned int w0;
    unsigned short h1[4];
    unsigned int w2[3];
} PickupHealthRow;

typedef struct PickupSpecialRow {
    unsigned int w0;
    unsigned short h1[4];
    unsigned int w2;
} PickupSpecialRow;

extern PickupPowerupRow g_pickupPowerupDefinitions[4];
extern PickupWeaponRow g_pickupWeaponDefinitions[6];
extern PickupHealthRow g_pickupHealthDefinitions[8];
/* The cartridge symbols for the life and targeted storage units. */
extern PickupWeaponRow g_pickupSingleDefinitions[2];
extern PickupSpecialRow g_pickupTargetedDefinitions[16];
extern PickupSpecialRow g_pickupSpecialDefinitions[3];

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
