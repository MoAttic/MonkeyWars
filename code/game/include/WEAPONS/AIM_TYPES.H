#include "PORT/PTR_OPS.H"
#line 1
#ifndef WEAPONS_AIM_TYPES_H
#define WEAPONS_AIM_TYPES_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"

typedef union AimOutput { CVector3 xyz; CQuatern full; Shared_Quad words; } AimOutput;

typedef struct AimController { char pad0[0x7e]; u8 active; } AimController;

#line 24

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
