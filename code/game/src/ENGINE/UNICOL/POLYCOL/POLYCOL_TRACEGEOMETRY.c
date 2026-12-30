#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/WORLD.H"
#include "COMMON/PROPGEOMETRY.H"
#include "ANIM/RAY180.H"
#include "COMMON/MOTION_STEP.H"
#include "ENGINE/UNICOL/POLYCOL/POLYCOL_TRACEGEOMETRY.H"
#include "WEAPONS/BARREL_GETIMPACTSLOT.H"
#include "RENDER/GETPACKSECTION.H"

/* 800C886C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800C886C */
unsigned int g_PolycolTracegeometryEncodedWords[1] = {
    0x4F000000,
};
#endif

/* 80241940_4.CPP */
extern s32 CCollision_TestSegmentPolygon(void *, s32 *, s32);

extern void Plane_BuildBoxFace0(s32 *, void *);

extern void Plane_BuildBoxFace1(s32 *, void *);

extern void Plane_BuildBoxFace2(s32 *, void *);

extern void Plane_BuildBoxFace3(s32 *, void *);

extern void Plane_BuildBoxFace4(s32 *, void *);

extern void Plane_BuildBoxFace5(s32 *, void *);

s32 CCollision_TestRayCylinder(void *, void *, f32, float, f32, s32, s32 *, s32);

s32 CCollision_TestSegmentDisk(void *, s32 *, void *, f32, s32);

/* Gathers the pieces a ray sweeps through from the visible sectors recorded in g_world.sectors: for each sector whose
 * rectangle, grown by the ray's radius, overlaps the ray's rectangle and is hit by it, each visible prop of the
 * sector's resource whose grown box overlaps the ray's box and is hit is recorded with its hit parameter (at most 128).
 * The hits are sorted and, while nearer than the ray's current nearest hit, each is handed to
 * CPolyCollision_TraceElementMesh with a context holding the ray, its look-at matrix and segment spacing. */
typedef struct PropSetHeader {
    s32 size;
    s32 count;
} PropSetHeader;

extern s32 CCollision_IntersectSegmentBox(ActorMotion *, Box *, f32 *);

extern s32 CCollision_IntersectSegmentRectangle(ActorMotion *, CQuatern *, f32 *);

extern void CPolyCollision_TraceElementMesh(ContextB0 *);

#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"

s32 CPolyCollision_TraceBoxFaces(ActorMotion *ray, void *unusedPlatform, void *corners, s32 *quad) {
    (void)unusedPlatform;
    s32 result;

    result = 0;
    if (ray->velocity.y > 0.0f) {
        *quad = 2;
        Plane_BuildBoxFace1(quad, corners);
        result = CCollision_TestSegmentPolygon(ray, quad, 1) != 0;
    }
    if ((ray->velocity.x != 0.0f) || (ray->velocity.z != 0.0f)) {
        *quad = 3;
        Plane_BuildBoxFace2(quad, corners);
        if (CCollision_TestSegmentPolygon(ray, quad, 1)) result = 1;
        Plane_BuildBoxFace3(quad, corners);
        if (CCollision_TestSegmentPolygon(ray, quad, 1)) result = 1;
        Plane_BuildBoxFace4(quad, corners);
        if (CCollision_TestSegmentPolygon(ray, quad, 1)) result = 1;
        Plane_BuildBoxFace5(quad, corners);
        if (CCollision_TestSegmentPolygon(ray, quad, 1)) result = 1;
    }
    if (ray->velocity.y < 0.0f) {
        *quad = 9;
        Plane_BuildBoxFace0(quad, corners);
        if (CCollision_TestSegmentPolygon(ray, quad, 1)) result = 1;
    }
    return result;
}

s32 CPolyCollision_TraceCylinderFaces(ActorMotion *ray, LevelActor *platform, void *corners, s32 *contactPolygon) {
    f32 radius;
    s32 hitFound;
    void *point;

    hitFound = 0;
    point = &platform->position0;
    radius = (((struct PlatformHeightView *)(platform->definition)))->cylinderRadius + ray->radius;
    if ((ray->velocity.x != 0.0f) || (ray->velocity.z != 0.0f)) {
        *contactPolygon = 3;
        hitFound = CCollision_TestRayCylinder(ray, point, radius, ((RayCornerBounds *) corners)->corners[0].y, ((RayCornerBounds *) corners)->corners[4].y, 1, contactPolygon, 1) != 0;
    }
    if (ray->velocity.y > 0.0f) {
        *contactPolygon = 2;
        Plane_BuildBoxFace1(contactPolygon, corners);
        if (CCollision_TestSegmentDisk(ray, contactPolygon, point, radius, 1)) hitFound = 1;
    }
    if (ray->velocity.y < 0.0f) {
        *contactPolygon = 9;
        Plane_BuildBoxFace0(contactPolygon, corners);
        if (CCollision_TestSegmentDisk(ray, contactPolygon, point, radius, 1)) hitFound = 1;
    }
    return hitFound;
}

void CPolyCollision_TraceWorldElements(ActorMotion *ray) {
    Box box;
    CQuatern rect;
    ContextB0 ctx;
    Hit8 hits[128];
    f32 t;
    CVector3 *start;
    CVector3 *end;
    Hit8 *hit;
    WorldSector *table;
    PropSetHeader *model;
    PlacedProp *element;
    s32 count;
    s32 hitCount;
    s32 segments;
    s32 remaining;
    s32 i;
    s32 j;

    start = &ray->start;
    end = &ray->end;
    ((ctx.ray) = (ray));
#line 134
    ((ctx.start) = (start));
#line 135
    ((ctx.end) = (end));
#line 136
    ctx.reach = ray->distance * ray->blend + ray->sweepExtentLast;
    if (ray->sweepExtentFirst != 0.0f) {
        segments = ((2) > ((s32) (ray->height / ray->sweepExtentFirst) + 1) ? (2) : ((s32) (ray->height / ray->sweepExtentFirst) + 1));
        ctx.segments = segments;
        ctx.step = (ray->height - 2.0f * ray->sweepExtentFirst) / (f32) (segments - 1);
    } else {
        ctx.segments = 1;
        ctx.step = 1.0f;
    }
    hit = hits;
    hitCount = 0;
    table = g_world.sectors;
    count = g_world.sectorCount;
    for (i = 0; i < count; i++) {
        rect.x = ((CQuatern *)(table[i].bounds))->x - ray->sweepExtentLast;
        rect.y = ((CQuatern *)(table[i].bounds))->y - ray->sweepExtentLast;
        rect.z = ((CQuatern *)(table[i].bounds))->z + ray->sweepExtentLast;
        rect.w = ((CQuatern *)(table[i].bounds))->w + ray->sweepExtentLast;
        if (ray->horizontalBounds[0] < rect.z && rect.x < ray->horizontalBounds[2] && ray->horizontalBounds[1] < rect.w &&
            rect.y < ray->horizontalBounds[3] &&CCollision_IntersectSegmentRectangle(ray, &rect, &t) != 0) {
            model = GetPackSection(((void *)(*((void **)(table[i].resource)))), 0);
            remaining = model->count;
            element = (PlacedProp *)(void *)(model + 1);
            /* A count below zero in the pack holds no prop. */
            while (remaining-- > 0) {
                if (hitCount >= 128) {
                    break;
                }
                if (!(element->flags & 0x10u)) {
                    box.min.x = element->min.x - ray->sweepExtentLast;
                    box.min.y = element->min.y - ray->sweepExtentLast;
                    box.min.z = element->min.z - ray->sweepExtentLast;
                    box.max.x = element->max.x + ray->sweepExtentLast;
                    box.max.y = element->max.y + ray->sweepExtentLast;
                    box.max.z = element->max.z + ray->sweepExtentLast;
                    if (box.min.x < ray->boundsMax.x && ray->boundsMin.x < box.max.x && box.min.z < ray->boundsMax.z &&
                        ray->boundsMin.z < box.max.z && box.min.y < ray->boundsMax.y && ray->boundsMin.y < box.max.y &&
                        CCollision_IntersectSegmentBox(ray, &box, &t) != 0) {
                        hitCount++;
                        ((hit->element) = (element));
                        hit->t = t;
                        hit++;
                    }
                }
                element++;
            }
        }
    }
    if (hitCount != 0) {
        Graphu64_ComputeViewMatrix(&ctx.matrix, start, end, &g_collisionTraceViewUpVector);
        PpDecom_QuickSortRecords((char *) hits, (u32)hitCount, sizeof(Hit8), CPolyCollision_CompareHitFractions, CPolyCollision_SwapHits);
        hit = hits;
        for (j = 0; j < hitCount; j++, hit++) {
            if (!(hit->t < ray->blend)) {
                break;
            }
            element = (PlacedProp *)(hit->element);
            ((ctx.element) = (element));
            ctx.kind = Barrel_GetImpactSlot(element);
            if (ctx.kind == 9) {
                ctx.isKind9 = 1;
            } else {
                ctx.isKind9 = 0;
            }
            CPolyCollision_TraceElementMesh(&ctx);
        }
    }
}
