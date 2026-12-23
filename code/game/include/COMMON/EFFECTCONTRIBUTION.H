#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_EFFECTCONTRIBUTION_H
#define COMMON_EFFECTCONTRIBUTION_H
#include "TYPES.H"
#include <stddef.h>
/* Reset and accumulate the scale, weight and displacement of an effect. */
typedef struct EffectContribution {
    s32 id;
    s32 state;
    s32 stateC;
    s32 state10;
    f32 scale;
    f32 weight;
    f32 x, y, z;
} EffectContribution;

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/AIPROFILE.H"


struct AnimationFrameDefinition;
typedef struct AnimationFrameDefinition AnimationFrameDefinition;

/* One segment of a ribbon trail. Fx_AllocateRibbonSegment and Fx_AppendRibbonSegment return it. */
struct RibbonSegment {
    struct RibbonSegment *prev;
    struct RibbonSegment *next;
    f32 value; /* 0x8 */
    s32 wordC;
    CVector3 position; /* 0x10 */
    f32 scale; /* 0x1C */
    f32 scaleB; /* 0x20 */
    f32 scaleC; /* 0x24 */
    f32 matrices[2][16]; /* 0x28: double-buffered transforms, [0][0] and [1][0] are the fixed matrix words */
    f32 phase; /* 0xA8 */
    f32 segmentLength; /* 0xAC */
    s32 clearedWord; /* 0xB0 */
};
typedef struct RibbonSegment RibbonSegment;

struct Shade;
typedef struct Shade Shade;

struct EffectBoneNode;

struct ParticleActorListView;
typedef struct ParticleActorListView ParticleActorListView;

extern void Fx_RibbonNoop(void);

extern void Fx_ResetEffectContribution(EffectContribution *contribution, s32 effectId);

struct Particle;
typedef struct Particle Particle;

struct DefC;
typedef struct DefC DefC;

struct ChildB4;
typedef struct ChildB4 ChildB4;

struct DefC;
struct DefC {
    f32 initialLifetime;
    f32 minimumLifetime;
    f32 segmentLifetime;
};

struct ChildB4;
struct ChildB4 {
    struct ChildB4 *parent;
    struct ChildB4 *next;
    f32 remainingLifetime;
    int pc;
    CVector3 pos;
    CVector3 rot;
    Matrix mat[2];
    f32 fraction; /* 0xA8 */
    f32 length; /* 0xAC */
    struct Shared_Particle *attachedEntity;
};

struct Node44;
struct Node44 {
    int previousAddress;
    void *next;
#line 148
    void *definition;
#line 149
    char pc[16];
    struct Shared_Particle *attachedEntity;
    int p20;
    f32 lifetime;
    char p28[20];
    int flags;
    void *segments;
    f32 totalLength; /* 0x4C */
};

struct Node44;
typedef struct Node44 Node44;

extern float g_ribbonDistancePhaseScale;


extern float g_particleRibbonActorScale;

struct Morph;
typedef struct Morph Morph;


struct Shade;
struct Shade {
    u8 a;
    u8 b;
    u8 g;
    u8 r;
};

struct Blend;
struct Blend {
    Shade from;
    Shade to;
    u16 first;
    u16 second;
};


struct CROMSwoosh_t;
struct CROMSwoosh_t {
    char pad0[4];
    f32 span;
    f32 total;
    char padC[0x12 - 0xC];
    u8 closed;
    char pad13[0x16 - 0x13];
    u8 prim[3];
    u8 env[3];
    u8 kind;
    u8 textureScale;
    char pad1E[0x21 - 0x1E];
    u8 scaleS, scaleT, count;
    struct Blend blends[1];
};
/* CROMSwoosh_t in packaging/native/inst_cart_layouts.c: widths 4 4 4 4 2 then eighteen 1 = 36 header bytes,
 * followed by CROMSwooshPoint_t records of 4 4 2 2 = 12 bytes (struct Blend), so one blend makes 48. */
_Static_assert(sizeof(struct Blend) == 12, "pack swoosh point record");
_Static_assert(sizeof(struct CROMSwoosh_t) == 48, "pack swoosh record");
_Static_assert(offsetof(struct CROMSwoosh_t, closed) == 0x12, "pack swoosh record");
_Static_assert(offsetof(struct CROMSwoosh_t, prim) == 0x16, "pack swoosh record");
_Static_assert(offsetof(struct CROMSwoosh_t, scaleS) == 0x21, "pack swoosh record");
_Static_assert(offsetof(struct CROMSwoosh_t, blends) == 0x24, "pack swoosh record");
struct CROMSwoosh_t;

/* One impact mark record of the ribbon world: the two list links, the packed matrix the mark is drawn with and the
 * actor whose projected effect it is. */
struct Particle;
struct Particle {
    struct Particle *previous;
    struct Particle *next;
    PackedMatrixWords transform;
    void *owner; /* actor whose projected effect this is */
};

struct Blend;
typedef struct Blend Blend;

struct Blend;
struct Key;
struct Morph;

extern float g_particleQuadMatrixAxisScale;

extern float g_particleRibbonSpecialActorScale;

extern float g_particleQuadMatrixScale;

struct TexturedRibbonResourceView;

/* Shared four-vertex particle quad initialized by Match_InitParticleQuad. */
extern Vtx g_particleQuadVertices[4];


extern float g_effectUpQuaternionConstants;

struct ParticleActorListView;

struct TexturedRibbonResourceView;
typedef struct TexturedRibbonResourceView TexturedRibbonResourceView;

extern CQuatern *Fx_BuildUpAxisQuaternion(CQuatern *out, u32 bx, u32 by, u32 bz);


extern f32 g_detachedRibbonActorScale;
extern f32 g_detachedRibbonSpecialActorScale;
extern f32 g_detachedRibbonEntityScale;
extern f32 g_detachedRibbonSpecialEntityScale;
#if defined(__has_include)
#endif
#endif
