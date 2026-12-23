#include "PORT/PTR_OPS.H"
#line 1
#ifndef GAME_WEAPONSELECT_H
#define GAME_WEAPONSELECT_H
#include "TYPES.H"
#include "COMMON/S2.H"
struct WeaponSelectBrain {
    void *player;
#line 7
    char pad4[0x2E0];
    s32 switchTimer;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
