#include "PORT/PTR_OPS.H"
#line 1
#ifndef FX_PARTICLE_LIFECYCLE_H
#define FX_PARTICLE_LIFECYCLE_H
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "FX/PARTICLE_ATTACHMENT.H"
/* The common particle remains 0x1DC bytes; sound and list state follow it. */
typedef struct LiveParticle {
    Shared_Particle particle;
    void *sound;
#line 9
    f32 scale;
} LiveParticle;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
