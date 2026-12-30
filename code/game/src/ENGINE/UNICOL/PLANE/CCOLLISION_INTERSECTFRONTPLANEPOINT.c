#include <math.h>
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OUTPUT.H"
#include "ANIM/RAY180.H"
#include "stddef.h"
#include "COMMON/BALLISTICPARAMS.H"
#include "ANIM/CCOLLISION_GETCONTACTYAW.H"
#include "ENGINE/UNICOL/PLANE/CCOLLISION_INTERSECTFRONTPLANEPOINT.H"

/* 80241170_2.CPP */
/* The definition takes the fraction as f32. A float bit cast to u32 would travel in an integer register on x86_64. */
void Graphu64_InterpolateVector(CVector3 *, f32, void *, void *);

/* Tests a point against every edge plane of a polygon. */

 /* extern */
void Graphu64_CrossVectors(f32 *, void *, f32 *);

s32 CCollision_IntersectFrontPlaneFraction(SurfaceHit *poly,void *start, void *segmentEnd, f32 *outputFraction) {
    f32 segmentDirection[3];
    f32 planeToStart[3];
    f32 normalDotDirection;
    f32 hitFraction;
    s32 result;

    if (poly->kind == 0) {
        return 0;
    }
    Graphu64_SubtractVectors((CVector3 *)(void *)segmentDirection, segmentEnd, start);
    normalDotDirection = (poly->normal.x * segmentDirection[0]) + (poly->normal.y * segmentDirection[1]) + (poly->normal.z * segmentDirection[2]);
    result = 0;
    /* A dot product that is not a number is no hit: it would hand a NaN position to the actor. */
    if (normalDotDirection < 0.0f) {
        Graphu64_SubtractVectors((CVector3 *)(void *)planeToStart, start, &poly->vertices[0]);
        result = 1;
        hitFraction = -((poly->normal.x * planeToStart[0]) + (poly->normal.y * planeToStart[1]) + (poly->normal.z * planeToStart[2])) / normalDotDirection;
    } else {
        hitFraction = g_frontPlaneIntersectionInitialFraction;
    }
    *outputFraction = hitFraction;
    return result;
}

/* extern */
s32 CCollision_IsPointInsidePolygon(SurfaceHit *poly, void *testPoint) {
    f32 edgePlaneNormal[3];
    f32 edgeVector[3];
    f32 vertexToPoint[3];
    s32 vertexTotal;
    CVector3 *vertexCursor;
    s32 remainingEdges;
    CVector3 *previousVertex;
    vertexTotal = poly->vertexCount;
    if (vertexTotal == 1) {
        return 1;
    }
    previousVertex = &poly->vertices[vertexTotal - 1];
    vertexCursor = poly->vertices;
    remainingEdges = vertexTotal;
    remainingEdges = remainingEdges - 1;
    for (; remainingEdges != -1; vertexCursor++, remainingEdges--) {
        Graphu64_SubtractVectors((CVector3 *)(void *)edgeVector, vertexCursor, previousVertex);
        Graphu64_CrossVectors(edgePlaneNormal, &poly->normal, edgeVector);
        Graphu64_SubtractVectors((CVector3 *)(void *)vertexToPoint, testPoint, previousVertex);
        previousVertex = vertexCursor;
        if (edgePlaneNormal[0]*vertexToPoint[0]+edgePlaneNormal[1]*vertexToPoint[1]+edgePlaneNormal[2]*vertexToPoint[2] > 0.0f) return 0;
    }
    return 1;
}

s32 CCollision_IsPointInsideDisk(void *poly, void *point, f32 radius, void *testPoint) {
    (void)poly;
    CVector3 *first = point;
    CVector3 *second = testPoint;
    f32 dx = first->x - second->x;
    f32 dz = first->z - second->z;
    s32 result = 1;
    if (!((dx * dx + dz * dz) <= (radius * radius))) {
        result = 0;
    }
    return result;
}

f32 CCollision_GetSurfaceHeight(SurfaceHit *query, f32 x, f32 z) {
    CVector3 normal;
    CVector3 point;

    normal = query->normal;
    if (normal.y == 0.0f) {
        return query->vertices[0].y;
    }
    point = query->vertices[0];
    return (((point.z - z) * normal.z) + ((point.x - x) * normal.x) + (point.y * normal.y)) / normal.y;
}

/* 802412C0.CPP */
f32 CCollision_GetContactYaw(f32 *contactRecord) {
    f32 magnitude;
    f32 result;
    f32 zero;

    magnitude = sqrtf((contactRecord[18] * contactRecord[18]) + (contactRecord[20] * contactRecord[20]));
    zero = 0.0f;
    if (magnitude == zero) {
        return zero;
    }
    result = Graphu64_ArcCos(contactRecord[20] / magnitude);
    if (!(zero < contactRecord[18])) {
        result = -result;
    }
    return result;
}
