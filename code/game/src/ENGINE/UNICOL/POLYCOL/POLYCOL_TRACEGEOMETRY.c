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
#include "PORT/GAME_FAIL.H"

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
 * sector's resource whose grown box overlaps the ray's box and is hit is recorded with its hit parameter.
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

static bool spans_meet(f32 low, f32 high, f32 otherLow, f32 otherHigh) {
    return low < otherHigh && otherLow < high;
}

/* Grows one side of a box by the extent of the sweep, and tells whether the ray spans any of it. */
static bool grown_side_meets(f32 *low, f32 *high, f32 extent, f32 rayLow, f32 rayHigh) {
    *low -= extent;
    *high += extent;
    return spans_meet(*low, *high, rayLow, rayHigh);
}

/* Whether the path of a ray enters the rectangle of a sector, widened by the extent of the sweep. */
static bool enters_sector(ActorMotion *ray, const CQuatern *bounds) {
    CQuatern rect;
    f32 t;

    rect.x = bounds->x - ray->sweepExtentLast;
    rect.y = bounds->y - ray->sweepExtentLast;
    rect.z = bounds->z + ray->sweepExtentLast;
    rect.w = bounds->w + ray->sweepExtentLast;
    const bool across = spans_meet(rect.x, rect.z, ray->horizontalBounds[0], ray->horizontalBounds[2]);
    if (!across || !spans_meet(rect.y, rect.w, ray->horizontalBounds[1], ray->horizontalBounds[3])) {
        return false;
    }
    return CCollision_IntersectSegmentRectangle(ray, &rect, &t) != 0;
}

/* Tests the box of a placed prop, one axis at a time, and tells where the ray enters it. */
static bool hits_prop(ActorMotion *ray, const PlacedProp *element, f32 *t) {
    const f32 extent = ray->sweepExtentLast;
    if (element->flags & 0x10u) {
        return false;
    }
    Box box = {.min = element->min, .max = element->max};
    const bool across = grown_side_meets(&box.min.x, &box.max.x, extent, ray->boundsMin.x, ray->boundsMax.x) &&
                        grown_side_meets(&box.min.z, &box.max.z, extent, ray->boundsMin.z, ray->boundsMax.z);
    return across && grown_side_meets(&box.min.y, &box.max.y, extent, ray->boundsMin.y, ray->boundsMax.y) &&
           CCollision_IntersectSegmentBox(ray, &box, t) != 0;
}

/* Adds the props of a sector that the ray hits. */
static void collect_props(ActorMotion *ray, const WorldSector *sector, MoTechSweepHits *hits) {
    PropSetHeader *model = GetPackSection(((void *)(*((void **)(sector->resource)))), 0);
    PlacedProp *element = (PlacedProp *)(void *)(model + 1);
    s32 remaining = model->count;
    f32 t;

    /* A count below zero in the pack holds no prop. */
    for (; remaining-- > 0; element++) {
        if (hits_prop(ray, element, &t) && !motech_sweep_hits_add(hits, element, t)) {
            // invariant: the few bytes that a hit takes are always there
            G_Fatal("no memory to trace %zu props", hits->count);
        }
    }
}

/* Traces the meshes of the hit props, nearest first, until one lies past the nearest contact. */
static void trace_prop_hits(ContextB0 *ctx, const MoTechSweepHits *hits) {
    ActorMotion *ray = ctx->ray;

    Graphu64_ComputeViewMatrix(&ctx->matrix, ctx->start, ctx->end, &g_collisionTraceViewUpVector);
    PpDecom_QuickSortRecords((char *) hits->items, (u32)hits->count, sizeof hits->items[0], CPolyCollision_CompareHitFractions, CPolyCollision_SwapHits);
    for (size_t j = 0; j < hits->count; j++) {
        if (!(hits->items[j].at < ray->blend)) {
            break;
        }
        PlacedProp *element = (PlacedProp *)(hits->items[j].object);
        ctx->element = element;
        ctx->kind = Barrel_GetImpactSlot(element);
        ctx->isKind9 = ctx->kind == 9;
        CPolyCollision_TraceElementMesh(ctx);
    }
}

void CPolyCollision_TraceWorldElements(ActorMotion *ray) {
    ContextB0 ctx;
    MoTechSweepHits hits;

    motech_sweep_hits_start(&hits);
    const WorldSector *table = g_world.sectors;
    const s32 count = g_world.sectorCount;
    for (s32 i = 0; i < count; i++) {
        if (enters_sector(ray, (const CQuatern *)(table[i].bounds))) {
            collect_props(ray, &table[i], &hits);
        }
    }
    if (hits.count != 0) {
        PolyCol_StartSweep(&ctx, ray);
        trace_prop_hits(&ctx, &hits);
    }
    motech_sweep_hits_end(&hits);
}
