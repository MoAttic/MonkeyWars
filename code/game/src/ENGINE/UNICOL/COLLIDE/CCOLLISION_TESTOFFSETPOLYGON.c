#include <math.h>
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "TYPES.H"
#include "ENGINE/UNICOL/PLANE.H"
#include "ANIM/CCOLLISION_TESTOFFSETPOLYGON.H"

/* Tests a swept sphere against a polygon: shifts the ray from 0x44 to 0x50 back along the polygon normal by
 * the radius (plus an optional offset), intersects the shifted ray with the polygon's plane through
 * CCollision_IntersectFrontPlaneFraction under the same acceptance rules as CCollision_TestSegmentPolygon, requires the shifted hit point to pass
 * Plane_TestPointNearPolygon at that radius, then places the hit on the unshifted ray and optionally keeps the polygon
 * as the ray's nearest hit. Adapted from CCollision_TestSegmentPolygon with its static acceptance helper.
 */

extern s32 CCollision_IntersectFrontPlaneFraction(SurfaceHit *,CVector3 *, CVector3 *, f32 *);
extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);
extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

/* Every comparison is written so a NaN fails it: a hit stores the fraction into the motion. */
static inline s32 accepts(ActorMotion *ray, SurfaceHit *poly) {
    if (!isfinite(poly->t)) {
        return 0;
    }
    if (poly->t <= 0.0f) {
        if (poly->kind == 7) {
            return 0;
        }
        if ((u32)(poly->type - 5) < 2) {
            return 0;
        }
        if (!(poly->t * ray->distance >= -(g_collisionSlackThreshold * g_collisionSlackThresholdFactors_de[0]))) {
            return 0;
        }
    }
    if (!(poly->t < ray->blend)) {
        return 0;
    }
    return 1;
}

s32 CCollision_TestOffsetPolygon(ActorMotion *ray, CVector3 *offset, f32 radius, SurfaceHit *poly, s32 keep) {
    CVector3 start;
    CVector3 end;
    CVector3 shift;
    CVector3 hit;

    if (offset != 0) {
        Graphu64_ScaleVector(&shift, &poly->normal, -radius);
        Graphu64_AddVec3(&shift, &shift, offset);
    } else {
        shift.x = 0.0f;
        shift.y = 0.0f;
        shift.z = 0.0f;
    }
    Graphu64_AddVec3(&start, &ray->start, &shift);
    Graphu64_AddVec3(&end, &ray->end, &shift);
    if (CCollision_IntersectFrontPlaneFraction(poly, &start, &end, &poly->t) == 0) {
        return 0;
    }
    if (accepts(ray, poly) == 0) {
        return 0;
    }
    Graphu64_InterpolateVector(&hit, poly->t, &start, &end);
    if (Plane_TestPointNearPolygon(poly, &hit, radius) == 0) {
        return 0;
    }
    Graphu64_InterpolateVector(&poly->hit, poly->t, &ray->start, &ray->end);
    if (keep != 0) {
        ActorMotion_StoreNearestSurfaceHit(ray, poly);
    }
    return 1;
}
