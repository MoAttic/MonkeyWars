#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#define COMMON_PARTICLE_ATTACHMENT_AND_OWNER_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"










struct ParamsParticleInitializeAttachmentsAndSound;
struct ParamsParticleInitializeAttachmentsAndSound {
    char pad0[6];
    s8 resourceId;
    s8 attachmentIndex;
    char pad8[4];
    s16 soundId;
};


















struct ParamsParticleInitializeAttachmentsAndSound;
typedef struct ParamsParticleInitializeAttachmentsAndSound ParamsParticleInitializeAttachmentsAndSound;

struct TrailNode;
struct TrailNode {
    char pad0[0x38];
    void *state;
};
struct TrailState;
struct TrailState {
    char pad0[0xC];
    s8 count;
};
/* The trail header of a particle effect (effect pack section): 12 + 1 = 13 bytes. */
_Static_assert(sizeof(struct TrailState) == 13, "trail state record");
struct TrailState;

extern float g_particleAveragePositionConstants[2];


struct ParticleResourceHandleEntry;
struct ParticleResourceHandleEntry {
    int state;
    void *handle;
#line 136
    char pad8[0xC];
};








struct ParticleResourceHandleEntry;
typedef struct ParticleResourceHandleEntry ParticleResourceHandleEntry;







#if defined(__has_include)
#endif
#endif
