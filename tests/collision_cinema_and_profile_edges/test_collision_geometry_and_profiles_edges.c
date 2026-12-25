/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real collision math and collision profiles under degenerate, grazing, non finite and huge
 * inputs. */
#include "ANIM/RAY180.H"
#include "COLLIDE/COLLIDE.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OBJB.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "ENGINE/UNICOL/PLANE.H"
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

extern s32 CCollision_TestRayCylinder(ActorMotion *, CVector3 *, f32, f32, f32, s32, SurfaceHit *,
                                      s32);
extern s32 CCollision_TestSegmentDisk(ActorMotion *, SurfaceHit *, CVector3 *, f32, s32);
extern s32 CCollision_TestSegmentPolygon(ActorMotion *, SurfaceHit *, s32);
extern s32 CCollision_TestOffsetPolygon(ActorMotion *, CVector3 *, f32, SurfaceHit *, s32);
extern s32 CCollision_IntersectSegmentBox(ActorMotion *, Box *, f32 *);
extern s32 CCollision_IntersectSegmentRectangle(ActorMotion *, CQuatern *, f32 *);
extern s32 CCollision_IntersectFrontPlaneFraction(SurfaceHit *, void *, void *, f32 *);
extern s32 CCollision_IsPointInsidePolygon(SurfaceHit *, void *);
extern s32 CCollision_IsPointInsideDisk(void *, void *, f32, void *);
extern f32 CCollision_GetSurfaceHeight(SurfaceHit *, f32, f32);
extern f32 CCollision_DistanceToSegment(CVector3 *, CVector3 *, CVector3 *);
extern void CCollision_ExpandBoxCoordinates(float *, float *);
extern void CCollision_SetSweepRange(ActorMotion *, f32, f32, f32, f32);
extern void CPolyCollision_TraceCeilingTriangle(ActorMotion *);
extern void PolyCol_TraceMeshTriangle(ContextB0 *, CollisionVertex **);
extern void CPlane_BuildTriangleNormal(SurfaceHit *);

Shared_World g_world;
/* A display list of resident.c names it, and a sanitized build keeps every table. */
Shared_ParticleLighting g_playerModelLighting[1];
static Shared_Surface surface;
static const Shared_Surface *surface_record;

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *modelIndex) {
    (void)world;
    (void)modelIndex;
    return surface_record;
}

static const float HUGE_COORD = 1e15f;

static CVector3 vec(float x, float y, float z) {
    CVector3 v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static bool near(float a, float b) {
    return fabsf(a - b) <= 1e-5f * fmaxf(1.0f, fabsf(b));
}

static bool at(CVector3 v, float x, float y, float z) {
    return near(v.x, x) && near(v.y, y) && near(v.z, z);
}

static ActorMotion sweep(CVector3 from, CVector3 to) {
    ActorMotion m;
    memset(&m, 0, sizeof m);
    m.start = from;
    m.end = to;
    m.velocity = vec(to.x - from.x, to.y - from.y, to.z - from.z);
    m.distance = sqrtf(m.velocity.x * m.velocity.x + m.velocity.y * m.velocity.y +
                       m.velocity.z * m.velocity.z);
    m.blend = 1.0f;
    return m;
}

/* A square of half size `half` on y = 0 facing up. */
static SurfaceHit square(float half) {
    SurfaceHit p;
    memset(&p, 0, sizeof p);
    p.type = 1;
    p.kind = 1;
    p.vertexCount = 4;
    p.vertices[0] = vec(-half, 0.0f, -half);
    p.vertices[1] = vec(half, 0.0f, -half);
    p.vertices[2] = vec(half, 0.0f, half);
    p.vertices[3] = vec(-half, 0.0f, half);
    p.normal = vec(0.0f, 1.0f, 0.0f);
    return p;
}

static s32 cylinder(CVector3 from, CVector3 to, CVector3 center, float radius, SurfaceHit *hit) {
    ActorMotion m = sweep(from, to);
    memset(hit, 0, sizeof *hit);
    hit->type = 3;
    return CCollision_TestRayCylinder(&m, &center, radius, 1.0f, -1.0f, 0, hit, 1);
}

static void check_ray_cylinder(void) {
    const CVector3 from = vec(0.0f, 0.0f, 0.0f);
    const CVector3 to = vec(10.0f, 0.0f, 0.0f);
    CVector3 center = vec(5.0f, 0.0f, 0.0f);
    SurfaceHit hit;
    ActorMotion m = sweep(from, to);

    memset(&hit, 0, sizeof hit);
    hit.type = 3;
    Test_Check(CCollision_TestRayCylinder(&m, &center, 1.0f, 1.0f, -1.0f, 1, &hit, 1),
               "a head on ray hits");
    Test_Check(near(hit.t, 0.4f) && at(hit.hit, 4.0f, 0.0f, 0.0f) &&
                   at(m.normal, -1.0f, 0.0f, 0.0f),
               "the hit stands on the near side with its normal away from the axis");
    Test_Check(near(m.blend, 0.4f) &&
                   !CCollision_TestRayCylinder(&m, &center, 1.0f, 1.0f, -1.0f, 1, &hit, 1),
               "an equal hit is not nearer than the stored one");

    m = sweep(from, to);
    Test_Check(!CCollision_TestRayCylinder(&m, &center, 1.0f, -1.0f, -2.0f, 1, &hit, 1) &&
                   m.blend == 1.0f,
               "a clipped hit leaves the motion alone");
    Test_Check(!cylinder(from, to, vec(5.0f, 0.0f, 1.0f), 1.0f, &hit),
               "a tangent ray grazes without a hit");
    Test_Check(cylinder(from, to, vec(5.0f, 0.0f, 0.999f), 1.0f, &hit),
               "a ray just inside the side hits");
    Test_Check(!cylinder(from, to, center, 0.0f, &hit), "a zero radius cylinder is never hit");
    Test_Check(!cylinder(from, from, center, 1.0f, &hit), "a zero length ray hits nothing");
    Test_Check(!cylinder(from, vec(0.0f, 10.0f, 0.0f), from, 1.0f, &hit),
               "a vertical ray hits no side");
    Test_Check(!cylinder(to, vec(20.0f, 0.0f, 0.0f), center, 1.0f, &hit),
               "a ray moving away misses");
    Test_Check(cylinder(center, to, center, 1.0f, &hit) && hit.t < 0.0f,
               "a start on the axis is within the slack");
    Test_Check(!cylinder(center, vec(15.0f, 0.0f, 0.0f), center, 2.0f, &hit),
               "a deeper start is past the slack");
    Test_Check(!cylinder(from, to, center, 1e20f, &hit) &&
                   !cylinder(from, to, center, INFINITY, &hit),
               "a radius that swallows the ray is past the slack");
    Test_Check(!cylinder(from, to, center, NAN, &hit) &&
                   !cylinder(from, to, vec(NAN, 0.0f, 0.0f), 1.0f, &hit) &&
                   !cylinder(from, vec(NAN, 0.0f, 0.0f), center, 1.0f, &hit) &&
                   !cylinder(from, vec(INFINITY, 0.0f, 0.0f), center, 1.0f, &hit),
               "non finite inputs miss");
    Test_Check(cylinder(from, vec(HUGE_COORD, 0.0f, 0.0f), vec(0.5f * HUGE_COORD, 0.0f, 0.0f),
                        1e13f, &hit) &&
                   near(hit.t, 0.49f),
               "a huge sweep hits where it should");
}

static void check_segment_disk(void) {
    SurfaceHit p = square(1.0f);
    ActorMotion m = sweep(vec(0.0f, 1.0f, 0.0f), vec(0.0f, -1.0f, 0.0f));
    CVector3 center = vec(0.0f, 0.0f, 0.0f);

    Test_Check(CCollision_TestSegmentDisk(&m, &p, &center, 0.0f, 0) && near(p.t, 0.5f),
               "a zero disk holds its center");
    center.x = 1.0f;
    Test_Check(CCollision_TestSegmentDisk(&m, &p, &center, 1.0f, 0), "the rim of the disk counts");
    Test_Check(!CCollision_TestSegmentDisk(&m, &p, &center, 0.999f, 0), "outside the rim misses");
    Test_Check(!CCollision_TestSegmentDisk(&m, &p, &center, NAN, 0), "a NaN radius misses");
    Test_Check(CCollision_TestSegmentDisk(&m, &p, &center, INFINITY, 0),
               "an endless disk holds every point");

    center.x = 0.0f;
    ActorMotion flat = sweep(vec(0.0f, 1.0f, 0.0f), vec(5.0f, 1.0f, 0.0f));
    ActorMotion point = sweep(center, center);
    ActorMotion up = sweep(vec(0.0f, -1.0f, 0.0f), vec(0.0f, 1.0f, 0.0f));
    Test_Check(!CCollision_TestSegmentDisk(&flat, &p, &center, 9.0f, 0) && p.t == 1.0f,
               "a parallel ray misses");
    Test_Check(!CCollision_TestSegmentDisk(&point, &p, &center, 9.0f, 0),
               "a zero length segment misses");
    Test_Check(!CCollision_TestSegmentDisk(&up, &p, &center, 9.0f, 0), "the back face is not hit");

    ActorMotion sunk = sweep(vec(0.0f, -0.5f, 0.0f), vec(0.0f, -2.5f, 0.0f));
    Test_Check(CCollision_TestSegmentDisk(&sunk, &p, &center, 1.0f, 0) && p.t < 0.0f,
               "a shallow start is pushed out");
    p.type = 5;
    Test_Check(!CCollision_TestSegmentDisk(&sunk, &p, &center, 1.0f, 0),
               "a water surface never pushes out");
    p.type = 1;
    sunk = sweep(vec(0.0f, -2.0f, 0.0f), vec(0.0f, -4.0f, 0.0f));
    Test_Check(!CCollision_TestSegmentDisk(&sunk, &p, &center, 1.0f, 0),
               "a deep start is past the slack");
    p.kind = 0;
    Test_Check(!CCollision_TestSegmentDisk(&m, &p, &center, 1.0f, 0),
               "a surface of kind 0 is not there");
}

static void check_segment_box(void) {
    Box box;
    float t = -7.0f;
    box.min = vec(-1.0f, -1.0f, -1.0f);
    box.max = vec(1.0f, 1.0f, 1.0f);

    ActorMotion m = sweep(vec(-3.0f, 0.0f, 0.0f), vec(1.0f, 0.0f, 0.0f));
    Test_Check(CCollision_IntersectSegmentBox(&m, &box, &t) && near(t, 0.5f),
               "a head on segment hits the near face");
    m.blend = 0.5f;
    Test_Check(!CCollision_IntersectSegmentBox(&m, &box, &t), "an equal hit is not nearer");
    m = sweep(vec(1.0f, 1.0f, 1.0f), vec(1.0f, 1.0f, 1.0f));
    Test_Check(CCollision_IntersectSegmentBox(&m, &box, &t) && t == 0.0f,
               "a point on the corner is inside");
    m = sweep(vec(2.0f, 2.0f, 2.0f), vec(2.0f, 2.0f, 2.0f));
    Test_Check(!CCollision_IntersectSegmentBox(&m, &box, &t), "a point outside is not hit");
    m = sweep(vec(-3.0f, 1.0f, 0.0f), vec(1.0f, 1.0f, 0.0f));
    Test_Check(CCollision_IntersectSegmentBox(&m, &box, &t) && near(t, 0.5f),
               "a ray along a face grazes it");
    m = sweep(vec(-3.0f, 1.001f, 0.0f), vec(1.0f, 1.001f, 0.0f));
    Test_Check(!CCollision_IntersectSegmentBox(&m, &box, &t), "a ray above the face passes");
    m = sweep(vec(NAN, 0.0f, 0.0f), vec(1.0f, 0.0f, 0.0f));
    Test_Check(!CCollision_IntersectSegmentBox(&m, &box, &t), "a NaN start misses");

    Box wide;
    wide.min = vec(HUGE_COORD, -HUGE_COORD, -HUGE_COORD);
    wide.max = vec(2.0f * HUGE_COORD, HUGE_COORD, HUGE_COORD);
    m = sweep(vec(0.0f, 0.0f, 0.0f), vec(2.0f * HUGE_COORD, 0.0f, 0.0f));
    Test_Check(CCollision_IntersectSegmentBox(&m, &wide, &t) && near(t, 0.5f),
               "a huge box is hit half way");

    CQuatern rect;
    rect.x = -1.0f;
    rect.y = -1.0f;
    rect.z = 1.0f;
    rect.w = 1.0f;
    m = sweep(vec(0.0f, 50.0f, -3.0f), vec(0.0f, 50.0f, 1.0f));
    Test_Check(CCollision_IntersectSegmentRectangle(&m, &rect, &t) && near(t, 0.5f),
               "a rectangle ignores the height");
    m = sweep(vec(5.0f, 0.0f, 5.0f), vec(5.0f, 9.0f, 5.0f));
    Test_Check(!CCollision_IntersectSegmentRectangle(&m, &rect, &t),
               "a vertical ray outside a rectangle misses");
}

static void check_polygons(void) {
    SurfaceHit p = square(1.0f);
    ActorMotion m = sweep(vec(0.0f, 1.0f, 0.0f), vec(0.0f, -1.0f, 0.0f));
    CVector3 probe;

    Test_Check(CCollision_TestSegmentPolygon(&m, &p, 1) && near(m.blend, 0.5f) &&
                   at(m.interpolated, 0.0f, 0.0f, 0.0f),
               "a segment through the square is stored");
    probe = vec(1.0f, 0.0f, 1.0f);
    Test_Check(CCollision_IsPointInsidePolygon(&p, &probe), "a corner is inside");
    probe.x = 1.001f;
    Test_Check(!CCollision_IsPointInsidePolygon(&p, &probe), "past a corner is outside");

    SurfaceHit line = square(1.0f);
    float t = -1.0f;
    line.vertexCount = 3;
    line.vertices[0] = vec(-1.0f, 0.0f, 0.0f);
    line.vertices[1] = vec(0.0f, 0.0f, 0.0f);
    line.vertices[2] = vec(1.0f, 0.0f, 0.0f);
    CPlane_BuildTriangleNormal(&line);
    Test_Check(at(line.normal, 0.0f, 0.0f, 0.0f), "a zero area triangle has no normal");
    m = sweep(vec(0.0f, 1.0f, 0.0f), vec(0.0f, -1.0f, 0.0f));
    Test_Check(!CCollision_TestSegmentPolygon(&m, &line, 1) && m.blend == 1.0f,
               "a zero area triangle is not hit");
    Test_Check(!CCollision_IntersectFrontPlaneFraction(&line, &m.start, &m.end, &t) && t == 1.0f,
               "no normal means no plane");

    SurfaceHit wide = square(HUGE_COORD);
    m = sweep(vec(0.0f, HUGE_COORD, 0.0f), vec(0.0f, -HUGE_COORD, 0.0f));
    Test_Check(CCollision_TestSegmentPolygon(&m, &wide, 0) && near(wide.t, 0.5f),
               "a huge square is hit half way");

    /* The corner point is 0.8 past two edge lines and 1.13 from the corner. */
    probe = vec(1.8f, 0.0f, -1.8f);
    Test_Check(Plane_TestPointNearPolygon(&p, &probe, 1.0f), "a floor measures to the edge lines");
    p.type = 3;
    Test_Check(!Plane_TestPointNearPolygon(&p, &probe, 1.0f), "a wall measures to the corner");
    Test_Check(Plane_TestPointNearPolygon(&p, &probe, 1.2f), "a wider radius reaches the corner");
    probe = vec(1.5f, 0.0f, 0.0f);
    Test_Check(Plane_TestPointNearPolygon(&p, &probe, 0.5f), "a grazing radius touches the edge");
    Test_Check(!Plane_TestPointNearPolygon(&p, &probe, 0.49f) &&
                   !Plane_TestPointNearPolygon(&p, &probe, 0.0f) &&
                   !Plane_TestPointNearPolygon(&p, &probe, -5.0f),
               "a short, zero or negative radius stays outside");
    p.type = 1;
    p.vertices[1] = p.vertices[0];
    probe = vec(0.0f, 0.0f, 0.5f);
    Test_Check(Plane_TestPointNearPolygon(&p, &probe, 0.1f),
               "a doubled corner divides nothing by zero");
}

static void check_offset_polygon(void) {
    SurfaceHit p = square(1.0f);
    CVector3 none = vec(0.0f, 0.0f, 0.0f);
    ActorMotion m = sweep(vec(0.0f, 3.0f, 0.0f), vec(0.0f, -1.0f, 0.0f));

    Test_Check(CCollision_TestOffsetPolygon(&m, NULL, 1.0f, &p, 0) && near(p.t, 0.75f),
               "no offset hits at the plane");
    Test_Check(CCollision_TestOffsetPolygon(&m, &none, 1.0f, &p, 0) && near(p.t, 0.5f) &&
                   at(p.hit, 0.0f, 1.0f, 0.0f),
               "a swept sphere stops a radius above the plane");
    Test_Check(CCollision_TestOffsetPolygon(&m, &none, 0.0f, &p, 0) && near(p.t, 0.75f),
               "a zero sphere is a point");
    m = sweep(m.start, m.start);
    Test_Check(!CCollision_TestOffsetPolygon(&m, &none, 1.0f, &p, 1),
               "a resting sphere hits nothing");
}

static void check_distance_and_height(void) {
    CVector3 a = vec(0.0f, 0.0f, 0.0f);
    CVector3 b = vec(10.0f, 0.0f, 0.0f);
    CVector3 p = vec(5.0f, 3.0f, 0.0f);

    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &p), 3.0f), "the distance to the middle");
    p = vec(-3.0f, 4.0f, 0.0f);
    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &p), 5.0f),
               "the distance clamps at the start");
    p = vec(13.0f, 4.0f, 0.0f);
    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &p), 5.0f),
               "the distance clamps at the end");
    Test_Check(near(CCollision_DistanceToSegment(&a, &a, &p), sqrtf(185.0f)),
               "coincident ends are one point");
    Test_Check(CCollision_DistanceToSegment(&a, &a, &a) == 0.0f, "three coincident points");
    b = vec(HUGE_COORD, 0.0f, 0.0f);
    p = vec(0.5f * HUGE_COORD, 1e13f, 0.0f);
    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &p), 1e13f), "a huge segment");

    SurfaceHit s = square(1.0f);
    s.normal = vec(1.0f, 0.0f, 0.0f);
    s.vertices[0].y = 7.0f;
    Test_Check(CCollision_GetSurfaceHeight(&s, HUGE_COORD, HUGE_COORD) == 7.0f,
               "a wall has its first height");
    s.normal = vec(0.0f, 1.0f, 0.0f);
    Test_Check(CCollision_GetSurfaceHeight(&s, HUGE_COORD, -HUGE_COORD) == 7.0f,
               "a level floor is level far away");

    Test_Check(CCollision_IsPointInsideDisk(&s, &a, 0.0f, &a) &&
                   !CCollision_IsPointInsideDisk(&s, &a, 1.0f, &b),
               "the disk test at both extremes");
}

static void check_box_expand_and_sweep_range(void) {
    static const int corners[24] = {0, 1, 2, 3, 1, 2, 3, 1, 5, 0, 1, 5,
                                    0, 4, 2, 3, 4, 2, 3, 4, 5, 0, 4, 5};
    float in[6] = {-HUGE_COORD, -0.0f, NAN, INFINITY, -INFINITY, HUGE_COORD};
    float out[25];

    out[24] = 42.0f;
    CCollision_ExpandBoxCoordinates(in, out);
    for (int i = 0; i < 24; ++i) {
        u32 got;
        u32 want;
        memcpy(&got, &out[i], sizeof got);
        memcpy(&want, &in[corners[i]], sizeof want);
        Test_Check(got == want, "the box corners copy their bits");
    }
    Test_Check(out[24] == 42.0f, "the expansion writes eight corners");

    ActorMotion m = sweep(vec(0.0f, 0.0f, 0.0f), vec(0.0f, 0.0f, 0.0f));
    CCollision_SetSweepRange(&m, 2.0f, 1.0f, 5.0f, 0.0f);
    Test_Check(near(m.sweepExtentLast, 6.024f),
               "the last extent is the higher bound and its margin");
    CCollision_SetSweepRange(&m, HUGE_COORD, 1.0f, -HUGE_COORD, 0.0f);
    Test_Check(m.sweepExtentLast == HUGE_COORD, "a huge low bound wins");
}

/* Drops a motion through the water height of a floor polygon and returns the motion. */
static ActorMotion trace_ceiling(CCollisionInfo2_t *settings, u16 *floor_index) {
    ActorMotion m = sweep(vec(1.0f, 1.0f, 1.0f), vec(1.0f, -1.0f, 1.0f));
    m.motionSettings = settings;
    m.floorPolygon = floor_index;
    CPolyCollision_TraceCeilingTriangle(&m);
    return m;
}

static void check_ceiling_triangle(void) {
    static CollisionBuildVertex v[3];
    static CollisionBuildTriangle triangle;
    static u16 floor_index[sizeof triangle / sizeof(u16)];
    CCollisionInfo2_t settings;

    memset(&settings, 0, sizeof settings);
    settings.dwFlags = 8;
    settings.GroundBehavior = 2;
    v[0] = (CollisionBuildVertex){0.0f, 0.0f, 0.0f, 0.0f};
    v[1] = (CollisionBuildVertex){0.0f, 0.0f, 4.0f, 0.0f};
    v[2] = (CollisionBuildVertex){4.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 3; ++i) {
        triangle.fields.v[i] = &v[i];
    }
    memcpy(floor_index, &triangle, sizeof triangle);
    surface_record = &surface;

    const ActorMotion m = trace_ceiling(&settings, floor_index);
    Test_Check(m.collisionState == 5 && near(m.blend, 0.5f) && m.mode == 2 &&
                   m.contactAuxValue == 1,
               "the surface is hit");
    settings.dwFlags = 8U | 0x100000U;
    Test_Check(trace_ceiling(&settings, floor_index).collisionState == 0,
               "a profile that passes the surface");
    settings.dwFlags = 0;
    Test_Check(trace_ceiling(&settings, floor_index).collisionState == 0,
               "a profile that ignores surfaces");
    settings.dwFlags = 8;
    surface_record = NULL;
    Test_Check(trace_ceiling(&settings, floor_index).collisionState == 0,
               "no model record, no surface");
    surface_record = &surface;
    v[2].ceiling = NAN;
    Test_Check(trace_ceiling(&settings, floor_index).collisionState == 0,
               "a NaN height gives no surface");
    v[2].ceiling = 100.0f;
    Test_Check(trace_ceiling(&settings, floor_index).collisionState == 0,
               "a near upright surface is skipped");
    v[2] = v[1];
    Test_Check(trace_ceiling(&settings, floor_index).collisionState == 0,
               "coincident corners give no surface");
    Test_Check(trace_ceiling(&settings, NULL).collisionState == 0, "no floor polygon, no surface");
}

/* Traces one mesh triangle with a point sweep and returns the contact type, 0 for none. */
static s32 mesh(const float corners[3][3], float wind) {
    static PlacedProp element;
    static float positions[3][3];
    CCollisionInfo2_t settings;
    CollisionVertex vertex[3];
    CollisionVertex *points[3] = {&vertex[0], &vertex[1], &vertex[2]};
    ContextB0 context;
    ActorMotion m = sweep(vec(1.0f, 1.0f, 1.0f), vec(1.0f, -1.0f, 1.0f));
    float identity[16] = {0};

    identity[0] = identity[5] = identity[10] = identity[15] = 1.0f;
    memcpy(element.matrix, identity, sizeof identity);
    memcpy(positions, corners, sizeof positions);
    memset(&settings, 0, sizeof settings);
    memset(&context, 0, sizeof context);
    memset(vertex, 0, sizeof vertex);
    for (int i = 0; i < 3; ++i) {
        vertex[i].position = positions[i];
    }
    /* The projected corners only decide the facing. */
    vertex[1].x = 1.0f;
    vertex[2].y = wind;
    /* A surface of kind 0 is not there. */
    settings.GroundBehavior = settings.WallBehavior = 1;
    m.motionSettings = &settings;
    context.ray = &m;
    context.element = &element;
    context.kind = 2;
    PolyCol_TraceMeshTriangle(&context, points);
    return m.collisionState;
}

static void check_mesh_triangle(void) {
    const float floor[3][3] = {{0.0f, 0.0f, 4.0f}, {0.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f}};
    const float line[3][3] = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 1.0f}, {2.0f, 0.0f, 2.0f}};
    const float point[3][3] = {{1.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 1.0f}};

    Test_Check(mesh(floor, -1.0f) == 1, "a facing floor triangle is hit");
    Test_Check(mesh(floor, 1.0f) == 0, "a turned away triangle is culled");
    Test_Check(mesh(floor, 0.0f) == 0, "a triangle seen edge on is culled");
    Test_Check(mesh(line, -1.0f) == 0, "a zero area triangle is not hit");
    Test_Check(mesh(point, -1.0f) == 0, "a triangle shrunk to a point is not hit");
}

static void check_profiles(void) {
    static CCollisionInfo2_t first[COLLISION_PROFILE_COUNT];

    CCollision_Initialize();
    memcpy(first, g_collisionProfiles, sizeof first);
    memset(g_collisionProfiles, 0xFF, sizeof first);
    CCollision_Initialize();
    CCollision_Initialize();
    for (int i = 0; i < COLLISION_PROFILE_COUNT; ++i) {
        const CCollisionInfo2_t *p = &g_collisionProfiles[i];
        const CCollisionInfo2_t *q = &first[i];
        /* Field by field: the setup writes no padding byte. */
        Test_Check(p->dwFlags == q->dwFlags && p->InstanceBehavior == q->InstanceBehavior &&
                       p->WallBehavior == q->WallBehavior &&
                       p->GroundBehavior == q->GroundBehavior &&
                       p->GravityAcceleration == q->GravityAcceleration &&
                       p->BounceReturnEnergy == q->BounceReturnEnergy &&
                       p->GroundFriction == q->GroundFriction && p->AirFriction == q->AirFriction &&
                       p->WaterFriction == q->WaterFriction,
                   "the setup restores NaN filled profiles");
        Test_Check(isfinite(p->GravityAcceleration) && isfinite(p->BounceReturnEnergy) &&
                       isfinite(p->GroundFriction) && isfinite(p->AirFriction) &&
                       isfinite(p->WaterFriction),
                   "every profile is finite");
    }
}

int main(void) {
    check_ray_cylinder();
    check_segment_disk();
    check_segment_box();
    check_polygons();
    check_offset_polygon();
    check_distance_and_height();
    check_box_expand_and_sweep_range();
    check_ceiling_triangle();
    check_mesh_triangle();
    check_profiles();
    return 0;
}
