#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SHARED_PARTICLEINSTANCE_H
#define COMMON_SHARED_PARTICLEINSTANCE_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

struct Shared_ParticleInstance;
struct Shared_ParticleInstance {
    u8 kind;
    s8 team;
    s8 modelVariant;
    s8 renderPass;
    u16 type;
    CVector3 pos;
    void *region;
    void *definition;
    CVector3 velocity;
    CVector3 motionAngles;
    void *attached;
    s32 instanceFlags;
    s32 motionIndex;
    f32 floorHeight;
    CVector3 floorDirection;
};


struct MemoryUsageStats;



struct ParticleKindIdEntry;
struct ParticleKindIdEntry {
    s16 kind;
    char pad[2];
    s16 id;
};
/* One row of the particle kind id table (DATA table): 2 + 2 + 2 = 6 bytes. */
_Static_assert(sizeof(struct ParticleKindIdEntry) == 6, "particle kind id record");







struct Shared_ParticleInstance;
typedef struct Shared_ParticleInstance Shared_ParticleInstance;

struct ParticleKindIdEntry;
typedef struct ParticleKindIdEntry ParticleKindIdEntry;







struct Shared_ParticleInstance;

struct Shared_ParticleInstance;


struct Shared_Particle;



extern float g_particleOwnerImpactDuration[2];




struct Shared_Particle;
typedef struct Shared_Particle Shared_Particle;
















struct Shared_ParticleColors;
struct Shared_ParticleColors {
    char pad0[0x6];
    u8 prim[3];
    u8 env[3];
};
_Static_assert(sizeof(struct Shared_ParticleColors) == 12, "particle color record");
struct Shared_ParticleFade;
struct Shared_ParticleFade {
    char pad0[0x5];
    s8 rangeMode;
    char pad6[0x3];
    s8 fadeIn;
    s8 fadeOut;
    char padB[0x3];
    s8 modeSelector;
};
/* CROMParticleColor_t is fifteen 1-byte fields in inst_cart_layouts.c (15 bytes): modeSelector is the last at 0xE. */
_Static_assert(sizeof(struct Shared_ParticleFade) == 15, "ParticleEffects color record");
_Static_assert(offsetof(struct Shared_ParticleFade, modeSelector) == 0xE, "ParticleEffects color record");
struct Shared_ParticleColors;
struct Shared_ParticleFade;
/* The descriptor's sine wobble (CROMParticleSineWave_t): random X/Y amplitude, frequency and phase pairs, then the
 * frames the wobble fades in over. */
struct Shared_ParticleSineWave {
    char reserved[0x18];
    s8 fadeInFrames; /* 0x18: m_nSineWaveFadeIn */
};
_Static_assert(sizeof(struct Shared_ParticleSineWave) == 25, "particle sine wave record");
/** The flag of an effect record whose texture takes the blood color of the match. */
#define EFFECT_BLOOD_COLORS 0x02000000U
struct Shared_Particle;
/**
 * Gives the palette the texture of a particle is drawn in, by its effect record and the blood color of the match.
 * @param particle The particle, its effect record set.
 * @return A TEXTURE_PALETTE value (TEXTURE/TEXTURE_PALETTE.H).
 */
extern s32 Particle_TexturePalette(const struct Shared_Particle *particle);
/** Gives the palette of the blood of the match, which its sprites, ribbons and marks share: a TEXTURE_PALETTE value. */
extern s32 Particle_BloodPalette(void);
/* The descriptor scaling (CROMParticleScale_t): random X/Y/Z scale pairs, then m_ShadowScale, m_NearScale, m_FarScale. */
struct Shared_ParticleScaling {
    u8 reserved0[0x18];
    f32 shadowScale;
    f32 nearScale;
    f32 farScale;
};
/* CROMParticleScale_t is nine 4-byte fields in inst_cart_layouts.c (36 bytes): 0x18 reserved + three f32. */
_Static_assert(sizeof(struct Shared_ParticleScaling) == 36, "ParticleEffects scale record");
_Static_assert(offsetof(struct Shared_ParticleScaling, shadowScale) == 0x18, "ParticleEffects scale record");
/* Two 24-byte directional-light records occupy particle +0xE0..+0x110. */
#include "COMMON/PARTICLE_LIGHTING.H"
/* Fourteen event slots: paired parameters followed by parallel ID arrays. */
struct Shared_ParticleEvents {
    struct IntPair parameters[14];
    u16 particles[14];
    u16 effects[14];
    u16 sounds[14];
};
extern void *GetPackSection(void *table, s32 index);
/* A pack reference of an effect record is a byte offset into section 0 of the pack. Offset 0 names its first record. */
static inline void *Effect_PackRef(void *resource, u32 ref) {
    return resource != 0 ? (char *)GetPackSection(resource, 0) + ref : 0;
}
struct Shared_Particle;
struct Shared_Particle {
    Shared_ParticleInstance inst;
    CVector3 attachmentPosition;
    s32 flags;
    PackedMatrixWords mtx[2];
    struct Shared_ParticleLighting lighting[2];
    s32 resource; /* 0x110 */
    s32 resourceSize; /* 0x114 */
    struct EffectEntry *desc;
    s32 texture[2]; /* the address and the size of its texture */
    void *effectOwnerId; /* the owner id the spawning group was keyed to */
    void *source; /* the particle or actor the effect was spawned from */
    void *owner;
#line 229
    s32 *ownerId;
    void *target;
#line 231
    struct CDLight_t *handle;
    f32 time;
    f32 frame;
    f32 lifetime;
    s16 life;
    s8 spriteFrame;
    s8 fixedSpriteFrame;
    CVector3 size;
    CVector3 growth;
    CVector3 prevPos;
    CVector3 direction; /* unit travel direction: aligns direction-frame particles, offsets space -8, axis of the wobble */
    CVector3 rot;
    CVector3 rotSpeed;
    f32 alpha;
    /* Sine wobble across (X) and up (Y) the travel direction (CParticle_t m_X/YSine*); amplitude > 0 moves it, < 0 only draws it offset. */
    f32 sineAngleX;
    f32 sineAngleY;
    f32 sineAngleSpeedX;
    f32 sineAngleSpeedY;
    f32 sineAmplitudeX;
    f32 sineAmplitudeY;
    s32 collisionFlags;
    s8 mode0;
    s8 mode1;
    s8 mode2;
    f32 restGate;
    f32 bounceReturnEnergy;
    f32 rotationScale;
    f32 airFriction;
    f32 waterFriction;
    s8 space; /* reference frame the particle is placed in (-8..2): Particle_ParentTransform_SharedParticleinstance picks its parent transform, Particle_BuildMatrix_SharedParticleinstance its ground clamp */
    union {
        s8 collisionNode; /* 0x1D1: skeleton node of the target a riding particle (flags 0x10000) follows */
        s8 quiver; /* a stuck particle's (flags 0x20000) quiver strength 0..127, decaying 3 a thirtieth of a second */
    };
    u8 prim[3];
    u8 env[3];
    u8 opacity;
    u8 activeSwooshes; /* CParticle_t m_ActiveSwooshes */
    u8 releaseRequested; /* an effect asked to be released */
    f32 initialMotion; /* the motion scale the effect starts with */
    void *list; /* the list the particle is queued on (m_pActiveList) */
    void *last; /* previous particle in that list */
    void *next; /* next particle in that list */
    void *drawLast; /* previous particle in the draw list */
    void *groupNext; /* next particle in the draw list */
    u32 sound; /* voice handle of the attached looping sound, 0 for none */
    f32 speed; /* the speed a scaled side yaw weapon effect starts with */
    struct LevelActor *lastHit; /* the last actor a contact projectile struck */
    f32 frameMoved; /* how far its last update moved frame */
    u32 frameBuild; /* g_gameFrameCounter of the frame of that update */
    u64 seenBy; /* one bit for each view that had it in sight */
    f32 quiverSeconds; /* into the thirtieth that settles the quiver */
};
#if defined(__i386__)
_Static_assert(offsetof(struct Shared_Particle, flags) == 0x5C, "particle layout");
_Static_assert(offsetof(struct Shared_Particle, lighting) == 0xE0, "particle layout");
_Static_assert(offsetof(struct Shared_Particle, resource) == 0x110, "particle layout");
_Static_assert(offsetof(struct Shared_Particle, desc) == 0x118, "particle layout");
_Static_assert(offsetof(struct Shared_Particle, opacity) == 0x1D4, "particle layout");
_Static_assert(offsetof(struct Shared_Particle, initialMotion) == 0x1D8, "particle layout");
#endif
/* Shared_Particle flags (CParticle_t m_dwFlags). */
#define PARTICLE_FLAG_RIDING 0x10000 /* follows a skeleton node of its target */
#define PARTICLE_FLAG_STUCK 0x20000 /* stuck in a surface; quivers */
#define PARTICLE_FLAG_MATRIX_BUILT 0x100000 /* its display matrix is built for this frame */
#define PARTICLE_FLAG_CARRIED 0x400000 /* placed through its owner's orientation */
#define PARTICLE_FLAG_ON_GROUND 0x800000 /* a settling particle lies on the floor */
/* Shared_ParticleDesc flags (CROMParticleEffect_t m_dwFlags). */
#define PARTICLE_EFFECT_STANDING 0x8 /* a sprite turns about its base, not its centre */
#define PARTICLE_EFFECT_SETTLES 0x400 /* a floor-aligned particle lands on the floor */
#define PARTICLE_EFFECT_OPACITY_SIZE 0x80000 /* with playback 1 its size follows its opacity */
/* Shared_Particle space: the frame a particle is drawn in (CParticle_t m_Alignment); Particle_ParentTransform
 * returns the matrix for each, Particle_BuildMatrix keeps the surface ones off their surface. */
enum ParticleAlignment {
    PARTICLE_ALIGN_TRAVEL = -8, /* along its travel direction */
    PARTICLE_ALIGN_WORLD = -7, /* world axes; a model turns to its direction */
    PARTICLE_ALIGN_BILLBOARD_UPRIGHT = -6, /* faces the camera, Y kept up */
    PARTICLE_ALIGN_FLAT = -5, /* lies flat, above the floor */
    PARTICLE_ALIGN_BILLBOARD = -4, /* faces the screen */
    PARTICLE_ALIGN_FLOOR = -3, /* lies on the floor, tilted to it */
    PARTICLE_ALIGN_CEILING = -2, /* tilted to the cached surface, below the ceiling */
    PARTICLE_ALIGN_BILLBOARD_ALT = -1, /* as PARTICLE_ALIGN_BILLBOARD */
    PARTICLE_ALIGN_EDGE_0 = 0, /* turned to edge 0..2 of a floor triangle */
    PARTICLE_ALIGN_EDGE_1 = 1,
    PARTICLE_ALIGN_EDGE_2 = 2
};
















typedef struct SteeringSettings {u8 pad0[0x10];u16 acceleration,speed;} SteeringSettings;
typedef struct CVector3_t AccelSteeringVec;
typedef struct { char pad[16]; u16 accel, limit; } AccelSteeringParams;
_Static_assert(sizeof(SteeringSettings) == 20, "steering settings record");
_Static_assert(sizeof(AccelSteeringParams) == 20, "accel steering record");
void Particle_SteerToward(Shared_Particle *, CVector3 *, f32);
#if defined(__has_include)
#endif
#endif
