#ifndef COMMON_SHARED_SCRATCH_H
#define COMMON_SHARED_SCRATCH_H
#include "COMMON/SHAREDPLAYER.H"

typedef struct Shared_Scratch Shared_Scratch;
struct Shared_Scratch {
    _Alignas(void *) s32 damage[8];
    CVector3 to;
};

#if defined(__has_include)
#endif
#endif
