#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OUTPUT_H
#define COMMON_OUTPUT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MOTION_STEP.H"

extern float g_collisionSegmentPolygonSlackFactor;

typedef struct SurfaceHit SurfaceHit;
struct SurfaceHit {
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
    Block70 block10C; /* the motion block of the contact */
    f32 t; /* 0xCC */
    CVector3 hit;
};

/* Keeps a surface hit as the nearest contact of a motion: the contact record of a motion is a surface hit spread over
 * named fields. */
static inline void ActorMotion_StoreNearestSurfaceHit(ActorMotion *motion, const SurfaceHit *hit) {
    motion->collisionState = hit->type;
    motion->damping = hit->response;
    motion->mode = hit->kind;
    motion->contactAuxValue = hit->category;
    motion->contactValue = (s32)hit->flags;
    motion->contactCount = hit->vertexCount;
    motion->contacts[0] = hit->vertices[0];
    motion->contacts[1] = hit->vertices[1];
    motion->contacts[2] = hit->vertices[2];
    motion->contacts[3] = hit->vertices[3];
    motion->normal = hit->normal;
    motion->hitActor = hit->input;
    motion->blockValue = hit->index;
    motion->block10C = hit->block10C;
    motion->blend = hit->t;
    motion->interpolated = hit->hit;
}

extern float g_collisionSlackThreshold;

/* The slack factor of an offset polygon, the unit a cylinder test divides by the length of the motion, and the slack
 * factor of a cylinder. */
extern f32 g_collisionSlackThresholdFactors_de[3];

extern float g_collisionContactSlackFactor;

extern float g_collisionCylinderRangeMargin;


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
