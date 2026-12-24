#ifndef COMMON_PICKUP_DATA_ROWS_H
#define COMMON_PICKUP_DATA_ROWS_H
#include <stdint.h>

/* The pickup definition rows of the data tables, each ending in the pointer wide address of its pickup handler.
   Their field order is that of the cartridge rows in COMMON/PICKUP_DEFINITIONS.H. */
typedef struct PickupPowerupData {
    unsigned int w0;
    unsigned short h1[8];
    uintptr_t handler;
} PickupPowerupData;

typedef struct PickupWeaponData {
    unsigned int w0;
    unsigned short h1[6];
    uintptr_t handler;
} PickupWeaponData;

typedef struct PickupSpecialData {
    unsigned int w0;
    unsigned short h1[4];
    uintptr_t handler;
} PickupSpecialData;

typedef struct PickupHealthParameters {
    unsigned int amount;
    unsigned int limit;
    uintptr_t handler;
} PickupHealthParameters;

typedef struct PickupHealthData {
    unsigned int w0;
    unsigned short h1[4];
    PickupHealthParameters w2;
} PickupHealthData;

/* The life and targeted rows of DATA/NATIVE/game_tables.c, which lead with a native label pointer. */
typedef struct PickupSingleData {
    const char *label;
    unsigned short h1[6];
    uintptr_t handler;
} PickupSingleData;

typedef struct PickupTargetedData {
    const char *label;
    unsigned short h1[4];
    uintptr_t handler;
} PickupTargetedData;
#endif
