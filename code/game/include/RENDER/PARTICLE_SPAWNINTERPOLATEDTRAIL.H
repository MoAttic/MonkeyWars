#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_PARTICLE_SPAWNINTERPOLATEDTRAIL_H
#define RENDER_PARTICLE_SPAWNINTERPOLATEDTRAIL_H
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/SHAREDPLAYER.H"
struct ObjParticleMarkNearbyObjects {
    char pad[4];
    unsigned short flags;
    char pad6[2];
    f32 pos[3];
    char pad14[0x138];
    short nearbyEffectFlags;
};
struct ResourcePayloadSizeView {
    void *payload;
#line 15
    s32 byteCount;
};
/* Only the leading magic and method word of a resource payload is read, at offset 0. */
struct RncCompressedResourceHeaderView {
    s32 magicAndMethod;
};
struct ParticleTrailEmitterView {
    char pad0[0x24];
    s32 mode;
    char pad28[0x100];
    CVector3 position128;
};
struct Shared_Particle;
extern float Particle_GetConditionalFirstValue(struct Shared_Particle *effect);
extern s32 Particle_RandomInclusiveCount(s32 maximumCount);
extern f32 Particle_GetConditionalSecondValue(struct Shared_Particle *effect);
extern void Particle_AdvanceRandomWhenNonzero(f32 value);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
