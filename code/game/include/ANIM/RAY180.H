#include "PORT/PTR_OPS.H"
#line 1
#ifndef ANIM_RAY180_H
#define ANIM_RAY180_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/ACTOR_DEFINITION.H"
struct CCollisionInfo2_t;

struct EntryC;
typedef struct EntryC EntryC;

struct Hit8;
struct Hit8 {
    void *element;
#line 54
    f32 t;
};

extern float g_frontPlaneIntersectionFallbackFraction;

struct RayEntryBlock;
typedef struct RayEntryBlock RayEntryBlock;




struct InputCPlatformCollisionLiftActorToSurface;
typedef struct InputCPlatformCollisionLiftActorToSurface InputCPlatformCollisionLiftActorToSurface;

struct ContextB0;
typedef struct ContextB0 ContextB0;




struct SurfaceHit;
typedef struct SurfaceHit SurfaceHit;

struct EntryC;
struct EntryC {
    void *resource;
#line 106
    void *rect;
#line 107
    s32 reservedWord;
};

struct CollisionShapeDefinition;
struct CollisionShapeDefinition {
    s32 flags;
    u16 kind;
    f32 radius;
    f32 halfWidth;
    f32 height;
    f32 halfDepth;
    CVector3 center;
};

struct PlatformCollisionQuery;
struct PlatformCollisionQuery {
    s32 word0;
    s32 word4;
    s32 word8;
    s32 wordC;
    s32 word10;
    u8 pad14[0x40];
    void *owner;
#line 130
    s32 index;
    u8 pad5C[0x84];
};


struct Footprint;
typedef struct Footprint Footprint;

extern float g_frontPlaneIntersectionInitialFraction;

struct PlatformHeightView;
/* A cylinder platform definition: the common header, then the first bound and the cylinder radius
 * (the definition header is 0x18 bytes and the radius sits at 0x1C). */
struct PlatformHeightView {
    ActorDefinitionHeader header;
    f32 boundsA;
    f32 cylinderRadius;
};

struct Footprint;
struct Footprint {
    char pad0[0x18];
    CVector3 corner[4];
    f32 pad48;
    f32 winding;
};





struct PlatformCollisionQuery;
typedef struct PlatformCollisionQuery PlatformCollisionQuery;

struct IntPair;


struct RayCornerBounds;
struct RayCornerBounds {
    CVector3 corners[8];
};

struct CollisionKindValueRecord;
struct CollisionKindValueRecord {
    u8 pad0[4];
    u16 kind;
    u8 pad6[2];
    f32 value;
};

struct CollisionKindValueRecord;
typedef struct CollisionKindValueRecord CollisionKindValueRecord;

struct RayEntryBlock;
struct RayEntryBlock {
    u8 pad[0x14];
    CollisionKindValueRecord entry;
};
_Static_assert(sizeof(struct RayEntryBlock) == 32, "pack record");

struct SurfaceHit;
struct SurfaceHit {
    s32 word0;
    s32 word4;
    s32 word8;
    s32 wordC;
    s32 word10;
    s32 valid; /* 0x14 */
    CVector3 point; /* 0x18 */
    CVector3 otherPoints[3]; /* 0x24: the other three corners of the contact polygon */
    CVector3 normal; /* 0x48 */
    void *input;
#line 228
    s32 index;
    Block70 block10C; /* the motion block of the contact */
    f32 blend;
    CVector3 interpolated;
};

/* Keeps a surface hit as the nearest contact of a motion: the last 0x80 bytes of the hit are the motion block, the blend
 * and the interpolated position. */
static inline void ActorMotion_StoreNearestSurfaceHit(ActorMotion *motion, const struct SurfaceHit *hit) {
    motion->collisionState = hit->word0;
    __builtin_memcpy(&motion->damping, &hit->word4, sizeof(motion->damping));
    motion->mode = hit->word8;
    motion->contactAuxValue = hit->wordC;
    motion->contactValue = hit->word10;
    motion->contactCount = hit->valid;
    motion->contacts[0] = hit->point;
    motion->contacts[1] = hit->otherPoints[0];
    motion->contacts[2] = hit->otherPoints[1];
    motion->contacts[3] = hit->otherPoints[2];
    motion->normal = hit->normal;
    motion->hitActor = hit->input;
    motion->blockValue = hit->index;
    motion->block10C = hit->block10C;
    motion->blend = hit->blend;
    motion->interpolated = hit->interpolated;
}

struct CollisionKindRecord;
struct CollisionKindRecord {
    u8 pad0[4];
    u16 kind;
};



struct ContextB0;
struct ContextB0 {
    void *ray;
#line 259
    void *start;
#line 260
    void *end;
#line 261
    MatrixF matrix;
    f32 reach;
    s32 segments;
    f32 step;
    void *element;
#line 266
    s32 kind;
    u32 flags; /* 0x60 */
    MatrixF transform; /* 0x64 */
    void *vertices;
#line 270
    s32 isKind9;
    char padAC[0x4];
};



struct CollisionProbe;
struct CollisionProbe {
    u8 kind;
    u8 pad01[7];
    f32 x;
    f32 y;
    f32 z;
    u8 pad14[0xC];
    f32 floor;
    u8 pad24[0x10];
    void *owner;
#line 290
    s32 flags38;
    u8 pad3C[0xC4];
    s32 flags100;
};

struct CollisionKindRecord;
typedef struct CollisionKindRecord CollisionKindRecord;

extern float g_platformCollisionHeightClearance;




struct CollisionProbe;
typedef struct CollisionProbe CollisionProbe;

struct InputCPlatformCollisionLiftActorToSurface;
struct InputCPlatformCollisionLiftActorToSurface {
    u8 kind;
    u8 pad01[7];
    f32 x;
    f32 y;
    f32 z;
    u8 pad14[0xC];
    f32 floor;
    u8 pad24[0x10];
    void *owner;
#line 360
    s32 flags38;
    u8 pad3C[0xC4];
    s32 flags100;
};

struct PlatformHeightView;
typedef struct PlatformHeightView PlatformHeightView;



struct RayCornerBounds;
typedef struct RayCornerBounds RayCornerBounds;

struct CollisionShapeDefinition;
typedef struct CollisionShapeDefinition CollisionShapeDefinition;

struct Hit8;
typedef struct Hit8 Hit8;

typedef struct CollisionVertex {
    f32 x, y, z;
    char padC[0xC];
    u32 clipFlags; /* 0x18 */
    void *position;
#line 393
} CollisionVertex;


extern void PolyCol_TraceMeshPart(ContextB0 *context, void *mesh, u32 index);

extern void CPolyCollision_SwapHits(Hit8 *leftHit, Hit8 *rightHit);
extern s32 CPolyCollision_CompareHitFractions(Hit8 *a, Hit8 *b);
extern void Graphu64_ComputeViewMatrix(MatrixF *, CVector3 *, CVector3 *, CVector3 *);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
