#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OUTPUT_H
#define COMMON_OUTPUT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MOTION_STEP.H"
struct CCollisionResults;
typedef struct CCollisionResults CCollisionResults;

struct World;

struct Polygon;
typedef struct Polygon Polygon;

extern float g_collisionSegmentPolygonSlackFactor;

struct Polygon;
struct Polygon {
    s32 type;
    f32 response; /* 0x04 */
    s32 kind;
    s32 category; /* 0x0C */
    u32 flags; /* 0x10 */
    s32 vertexCount; /* 0x14 */
    CVector3 vertices[4]; /* 0x18 */
    CVector3 normal; /* 0x48 */
    void *input;
    s32 index; /* 0x58 */
    char pad5C[0x70];
    f32 t; /* 0xCC */
    CVector3 hit;
};

typedef Polygon PolygonCCollisionTestSegmentPolygon;

_Static_assert(sizeof(((Polygon *)0)->pad5C) == sizeof(Block70), "the polygon payload is the motion block");

/* Keeps a polygon as the nearest contact of a motion: the contact record of a motion is a polygon spread over named fields. */
static inline void ActorMotion_StoreNearestPolygon(ActorMotion *motion, const Polygon *polygon) {
    motion->collisionState = polygon->type;
    motion->damping = polygon->response;
    motion->mode = polygon->kind;
    motion->contactAuxValue = polygon->category;
    motion->contactValue = (s32)polygon->flags;
    motion->contactCount = polygon->vertexCount;
    motion->contacts[0] = polygon->vertices[0];
    motion->contacts[1] = polygon->vertices[1];
    motion->contacts[2] = polygon->vertices[2];
    motion->contacts[3] = polygon->vertices[3];
    motion->normal = polygon->normal;
    motion->hitActor = polygon->input;
    motion->blockValue = polygon->index;
    __builtin_memcpy(&motion->block10C, polygon->pad5C, sizeof(motion->block10C));
    motion->blend = polygon->t;
    motion->interpolated = polygon->hit;
}

extern float g_collisionSlackThreshold;

extern float g_collisionContactSlackFactor;

struct CCollisionResults;
struct CCollisionResults {
    void *instance0;
    void *instanceValue4;
    Triple vec8;
    s32 value;
    Block70 block18;
    void *instance88;
    void *instanceValue8C;
    Triple vec90;
    u8 pad9C[0x28];
    void *instanceValueC4;
    Triple vecC8;
    s32 contactAuxValue;
    Triple actorRoom;
    Triple vecE4;
    Triple vecF0;
    s32 typeFC;
    s32 contactValue;
};

extern float g_collisionCylinderRangeMargin;

struct Reusable;
typedef struct Reusable Reusable;

extern f32 g_collisionBounceOrientationDampingBase;
extern f32 g_collisionBounceRemainingFractionBase;
extern f32 g_collisionSlideOrientationDampingBase;
extern f32 g_collisionSlideRemainingFractionBase;
extern f32 g_collisionPreservedSlideFractionBase;
extern f32 g_collisionBlendedSlideDampingBase;
extern f32 g_collisionBlendedSlideFractionBase;
extern f32 g_collisionSurfaceGravityScale;
extern CVector3 Graphu64_ProjectVectorPreservingLength(CVector3 *,CVector3 *);
#if defined(__has_include)
#endif
#endif
