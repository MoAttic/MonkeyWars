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
#include "ENGINE/UNICOL/BROADPHASE.H"
struct CCollisionInfo2_t;

struct EntryC;
typedef struct EntryC EntryC;

struct Hit8;
struct Hit8 {
    void *element;
#line 54
    f32 t;
};


struct ContextB0;
typedef struct ContextB0 ContextB0;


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


extern float g_frontPlaneIntersectionInitialFraction;

struct PlatformHeightView;
/* A cylinder platform definition: the common header, then the first bound and the cylinder radius
 * (the definition header is 0x18 bytes and the radius sits at 0x1C). */
struct PlatformHeightView {
    ActorDefinitionHeader header;
    f32 boundsA;
    f32 cylinderRadius;
};

/* The platform definition read from the pack: the common header, then the shape kind (1 cylinder, 2 box) at 0x18 and
 * the cylinder radius at 0x1C. */
struct RayEntryBlock {
    u8 pad0[0x18];
    u16 kind;
    u8 pad1A[2];
    f32 value;
};
_Static_assert(sizeof(struct RayEntryBlock) == 32, "pack record");
_Static_assert(offsetof(struct RayEntryBlock, kind) == 0x18, "pack record");
_Static_assert(offsetof(struct RayEntryBlock, value) == 0x1C, "pack record");
typedef struct RayEntryBlock RayEntryBlock;


struct IntPair;


struct RayCornerBounds;
struct RayCornerBounds {
    CVector3 corners[8];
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
    BroadBox touchable; /* what of the world the body can touch on its way */
};

extern float g_platformCollisionHeightClearance;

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
    void *position;
#line 393
} CollisionVertex;


/* Sets a context up for the sweep of a motion. The element and its transform follow for each prop. */
extern void PolyCol_StartSweep(ContextB0 *context, ActorMotion *ray);
extern void PolyCol_TraceMeshPart(ContextB0 *context, void *mesh, u32 index);

extern void CPolyCollision_SwapHits(void *left, void *right);
extern int CPolyCollision_CompareHitFractions(void *left, void *right);
extern void Graphu64_ComputeViewMatrix(MatrixF *, CVector3 *, CVector3 *, CVector3 *);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
