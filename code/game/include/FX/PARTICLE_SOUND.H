#include "PORT/PTR_OPS.H"
#line 1
#ifndef FX_PARTICLE_SOUND_H
#define FX_PARTICLE_SOUND_H
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
/* Sound-capable particles append their playback node to the common particle. */
typedef struct SoundParticle {
    Shared_Particle particle;
    void *sound;
#line 8
} SoundParticle;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
