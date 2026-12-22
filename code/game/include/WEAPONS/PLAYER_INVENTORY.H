#include "PORT/PTR_OPS.H"
#line 1
#ifndef WEAPONS_PLAYER_INVENTORY_H
#define WEAPONS_PLAYER_INVENTORY_H
#include "TYPES.H"
typedef struct WeaponStatus {
    u8 pad[0x78];
    u8 active;
    u8 pad79[0x8F - 0x79];
    u8 flag8F;
    u8 pad90;
    u8 out;
} WeaponStatus;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
