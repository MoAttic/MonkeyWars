#include <math.h>
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ANIM/CCOLLISION_TESTSEGMENTPOLYGON.H"

extern f32 CCollision_GetSurfaceHeight(Polygon *, f32, f32);


extern void Graphu64_ScaleVector(void *, void *, f32);


/* Tests a motion against a polygon: intersects the segment from start to end with the polygon's plane through
 * CCollision_IntersectFrontPlaneFraction and accepts a parameter nearer than the motion's current nearest hit, also allowing a slightly negative
 * one (above -g_collisionSlackThreshold * g_collisionSegmentPolygonSlackFactor scaled by the motion's distance) except for kind 7 and types 5 and
 * 6; the hit point is then placed with Graphu64_InterpolateVector and must lie inside the polygon (CCollision_IsPointInsidePolygon). On a
 * hit the polygon record is optionally kept as the motion's nearest contact. */









extern s32 CCollision_IntersectFrontPlaneFraction(PolygonCCollisionTestSegmentPolygon *, CVector3 *, CVector3 *, f32 *);

extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);

extern s32 CCollision_IsPointInsidePolygon(PolygonCCollisionTestSegmentPolygon *, CVector3 *);

static inline s32 accepts(ActorMotion *ray, PolygonCCollisionTestSegmentPolygon *poly) {
    if (poly->t <= 0.0f) {
        if (poly->kind == 7) {
            return 0;
        }
        if ((u32)(poly->type - 5) < 2) {
            return 0;
        }
        if (poly->t * ray->distance < -(g_collisionSlackThreshold * g_collisionSegmentPolygonSlackFactor)) {
            return 0;
        }
    }
    if (poly->t >= ray->blend) {
        return 0;
    }
    return 1;
}

/* Clips a segment against a polygon: measures the heights of its two ends through CCollision_GetSurfaceHeight,
   raises the far end by k_collisionSurfaceOffsetScales[1] scaled to 10.24, and when the squared flat length plus the
   squared height difference is not zero, moves the far end to the fraction Gu_Sqrtf_TurretMove returns
   for the flat share of that length, writing the interpolated height into the end y and the position into the end
   x and z. The orientation is then faded by what is left of one after the air friction of the motion settings, and not at all once that
   passes one. */

void CCollision_ProjectSegmentOntoSurface(ActorMotion *segment, Polygon *query) {
    f32 start;
    f32 span;
    f32 flat;
    f32 total;
    f32 dx;
    f32 dy;
    f32 share;
    f32 limit;
    f32 nx;
    f32 fade;

    start = CCollision_GetSurfaceHeight(query, segment->start.x, segment->start.z);
    span = (CCollision_GetSurfaceHeight(query, segment->end.x, segment->end.z) + (k_collisionSurfaceOffsetScales[1] * 10.24f)) - start;
    dx = segment->end.x - segment->start.x;
    dy = segment->end.z - segment->start.z;
    flat = (dx * dx) + (dy * dy);
    total = flat + (span * span);
    if (total == 0.0f) {
        segment->end.y = start;
        return;
    }
    share = sqrtf(flat / total);
    nx = segment->start.x + (share * (segment->end.x - segment->start.x));
    segment->end.y = start + (share * span);
    segment->end.x = nx;
    segment->end.z = segment->start.z + (share * (segment->end.z - segment->start.z));
    limit = segment->motionSettings->GroundFriction;
    if (1.0f < limit) {
        fade = 0.0f;
    } else {
        fade = 1.0f - limit;
    }
    Graphu64_ScaleVector(&segment->orientation, &segment->orientation, fade);
}

/** Thin wrapper around CCollision_ClearContactNormal. */
void CCollision_ResetContactNormal(ActorMotion *motion) {
    CCollision_ClearContactNormal(motion);
}

void CCollision_ClearContactNormal(ActorMotion *motion) {
    motion->contactNormal.x = 0.0f;
    motion->contactNormal.y = 0.0f;
    motion->contactNormal.z = 0.0f;
}

s32 CCollision_HasMatchingNormal(ActorMotion *motion, PolygonCCollisionTestSegmentPolygon *polygon) {
    s32 same;

    same = 0;
    if ((motion->contactNormal.x == polygon->normal.x) &&
        (motion->contactNormal.y == polygon->normal.y) &&
        (motion->contactNormal.z == polygon->normal.z)) {
        same = 1;
    }
    return same;
}

/** Copy the normal of a polygon into the contact normal of a motion. */
void CCollision_CopyPolygonNormal(ActorMotion *motion, const Polygon *polygon) {
    motion->contactNormal = polygon->normal;
}

s32 CCollision_TestSegmentPolygon(ActorMotion *ray, PolygonCCollisionTestSegmentPolygon *poly, s32 keep) {
    if (CCollision_IntersectFrontPlaneFraction(poly, &ray->start, &ray->end, &poly->t) == 0) {
        return 0;
    }
    if (accepts(ray, poly) == 0) {
        return 0;
    }
    Graphu64_InterpolateVector(&poly->hit, poly->t, &ray->start, &ray->end);
    if (CCollision_IsPointInsidePolygon(poly, &poly->hit) == 0) {
        return 0;
    }
    if (keep != 0) {
        ActorMotion_StoreNearestPolygon(ray, poly);
    }
    return 1;
}
