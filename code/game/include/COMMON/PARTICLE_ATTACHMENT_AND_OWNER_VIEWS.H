#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#define COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"




























struct TrailState;
struct TrailState {
    char pad0[0xC];
    s8 count;
};
/* The trail header of a particle effect (effect pack section): 12 + 1 = 13 bytes. */
_Static_assert(sizeof(struct TrailState) == 13, "trail state record");
struct TrailState;

extern float g_particleAveragePositionConstants[2];









#if defined(__has_include)
#endif
#endif
