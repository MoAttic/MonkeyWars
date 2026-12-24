#ifndef COMMON_SHARED_SCRATCH_H
#define COMMON_SHARED_SCRATCH_H
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/SHAREDPLAYER.H"

typedef struct Shared_Scratch Shared_Scratch;
struct Shared_Scratch {
    CDamageInfo damage;
    CVector3 to;
};

#if defined(__has_include)
#endif
#endif
