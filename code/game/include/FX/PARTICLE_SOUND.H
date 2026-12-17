#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FX_PARTICLE_SOUND_H
#define FX_PARTICLE_SOUND_H
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
/* Sound-capable particles append their playback node to the common particle. */
typedef struct SoundParticle {
    Shared_Particle particle;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sound;
#else
#line 7
    CacheResourceNode *sound; /* 0x1DC */
#endif
#line 8
} SoundParticle;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FX_PARTICLE_SOUND_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FX_PARTICLE_SOUND_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
