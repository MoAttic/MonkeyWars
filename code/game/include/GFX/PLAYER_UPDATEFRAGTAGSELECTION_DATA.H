#include "PORT/PTR_OPS.H"
#line 1
#ifndef GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H
#define GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H
#include "TYPES.H"
#include "COMMON/MTX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct Player1680 {
    char pad0[0x5DC];
    void *mount;
#line 10
    char pad5E0[0x1640 - 0x5E0];
    Mtx views[1];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
