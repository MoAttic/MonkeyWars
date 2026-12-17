#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FX_PARTICLE_LIFECYCLE_H
#define FX_PARTICLE_LIFECYCLE_H
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "FX/PARTICLE_ATTACHMENT.H"
/* The common particle remains 0x1DC bytes; sound and list state follow it. */
typedef struct LiveParticle {
    Shared_Particle particle;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sound;
#else
#line 8
    CacheResourceNode *sound;
#endif
#line 9
    f32 scale;
} LiveParticle;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FX_PARTICLE_LIFECYCLE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FX_PARTICLE_LIFECYCLE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
