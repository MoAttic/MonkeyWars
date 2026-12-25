/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Degenerate and hostile inputs for the ray, box, cylinder, disk, polygon and plane helpers of
 * UNICOL. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <string.h>

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

extern s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out);
extern s32 CCollision_IntersectSegmentRectangle(ActorMotion *ray, CQuatern *rect, f32 *t);
extern s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top,
                                      f32 bottom, s32 clip, SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestOffsetPolygon(ActorMotion *ray, CVector3 *offset, f32 radius,
                                        SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestSegmentPolygon(ActorMotion *ray, SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestSegmentDisk(ActorMotion *ray, SurfaceHit *poly, CVector3 *point,
                                      f32 radius, s32 keep);
extern s32 CCollision_IsNearerContact(ActorMotion *ray, BoxContactPolygon *polygon);
extern s32 CCollision_IntersectFrontPlaneFraction(SurfaceHit *poly, void *start, void *end,
                                                  f32 *out);
extern s32 CCollision_IsPointInsidePolygon(SurfaceHit *poly, void *point);
extern s32 CCollision_IsPointInsideDisk(void *poly, void *point, f32 radius, void *testPoint);
extern f32 CCollision_GetSurfaceHeight(SurfaceHit *query, f32 x, f32 z);
extern f32 CCollision_GetContactYaw(f32 *record);
extern f32 CCollision_DistanceToSegment(CVector3 *a, CVector3 *b, CVector3 *p);
extern s32 Plane_TestPointNearPolygon(SurfaceHit *polygon, CVector3 *point, f32 radius);
extern f32 CPlane_GetSlopeAngle(SurfaceHit *p, f32 x0, f32 z0, f32 x1, f32 z1);
extern void CPlane_ResetContact(ActorMotion *motion);
extern void CPlane_BuildTriangleNormal(SurfaceHit *object);
extern void Plane_BuildBoxFace0(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace1(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace2(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace3(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace4(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace5(SurfaceHit *quad, CVector3 *points);
extern void CCollision_ExpandBoxCoordinates(float *source, float *destination);
extern void CCollision_SetSweepRange(ActorMotion *range, f32 low, f32 count, f32 high, f32 extra);
extern void CCollision_SetUniformSweepExtent(ActorMotion *motion, float extent);
extern void CCollision_StoreContactResult(ActorMotion *contact);
extern void CCollision_UpdateSurfaceResponseFlags(ActorMotion *motion,
                                                  MotionContactResult *contact);
extern void CCollision_UpdateMaterialFlags(ActorMotion *motion, MotionContactResult *contact);
extern void CCollision_ProjectSegmentOntoSurface(ActorMotion *segment, SurfaceHit *query);
extern void CCollision_ResetContactNormal(ActorMotion *motion);

static unsigned checks;

static void check(bool condition, const char *description) {
    checks++;
    Test_Check(condition, description);
}

static bool near(f32 value, f32 expected) {
    return fabsf(value - expected) <= 0.001f * (1.0f + fabsf(expected));
}

/* Width and height pairs, from a single unit to a very large odd level. */
static const f32 sizes[][2] = {
    {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
#define SIZE_COUNT (sizeof sizes / sizeof sizes[0])

static ActorMotion motion;
static SurfaceHit surface;

static void move_between(f32 sx, f32 sy, f32 sz, f32 ex, f32 ey, f32 ez) {
    memset(&motion, 0, sizeof motion);
    motion.start = (CVector3){sx, sy, sz};
    motion.end = (CVector3){ex, ey, ez};
    motion.velocity = (CVector3){ex - sx, ey - sy, ez - sz};
    motion.distance =
        sqrtf(motion.velocity.x * motion.velocity.x + motion.velocity.y * motion.velocity.y +
              motion.velocity.z * motion.velocity.z);
    motion.blend = 1.0f;
}

/* A rectangle in the plane x = at that faces -x, height along y and width along z. */
static void make_wall(f32 at, f32 width, f32 height) {
    memset(&surface, 0, sizeof surface);
    surface.type = 1;
    surface.kind = 2;
    surface.vertexCount = 4;
    surface.vertices[0] = (CVector3){at, 0.0f, 0.0f};
    surface.vertices[1] = (CVector3){at, height, 0.0f};
    surface.vertices[2] = (CVector3){at, height, width};
    surface.vertices[3] = (CVector3){at, 0.0f, width};
    surface.normal = (CVector3){-1.0f, 0.0f, 0.0f};
}

static void test_segment_box(void) {
    f32 out;

    for (unsigned i = 0; i < SIZE_COUNT; i++) {
        f32 w = sizes[i][0], h = sizes[i][1];
        Box box = {{0.0f, 0.0f, 0.0f}, {w, h, 1.0f}};

        move_between(-w, h * 0.5f, 0.5f, w, h * 0.5f, 0.5f);
        out = -1.0f;
        check(CCollision_IntersectSegmentBox(&motion, &box, &out) == 1 && near(out, 0.5f),
              "box: x face entry");
        move_between(w * 0.5f, 2.0f * h, 0.5f, w * 0.5f, 0.0f, 0.5f);
        check(CCollision_IntersectSegmentBox(&motion, &box, &out) == 1 && near(out, 0.5f),
              "box: y face entry");
        move_between(w * 0.5f, h * 0.5f, 0.5f, w, h, 0.5f);
        check(CCollision_IntersectSegmentBox(&motion, &box, &out) == 1 && out == 0.0f,
              "box: start inside");
        move_between(-w, h, 0.5f, w, h, 0.5f);
        check(CCollision_IntersectSegmentBox(&motion, &box, &out) == 1,
              "box: a coplanar top face counts");
        move_between(-w, h + 1.0f, 0.5f, w, h + 1.0f, 0.5f);
        check(CCollision_IntersectSegmentBox(&motion, &box, &out) == 0,
              "box: a parallel ray above misses");
    }

    Box point = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    move_between(-1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &point, &out) == 1 && near(out, 0.5f),
          "box: a zero size box");
    move_between(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &point, &out) == 1 && out == 0.0f,
          "box: zero segment inside");
    move_between(2.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f);
    out = 7.0f;
    check(CCollision_IntersectSegmentBox(&motion, &point, &out) == 0 && out == 7.0f,
          "box: zero segment outside");

    Box inverted = {{1.0f, 1.0f, 1.0f}, {-1.0f, -1.0f, -1.0f}};
    move_between(-2.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &inverted, &out) == 0,
          "box: an inverted box is empty");

    Box unit = {{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}};
    move_between(NAN, 0.0f, 0.0f, 5.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &unit, &out) == 0, "box: a NaN start never hits");
    Box unordered = {{NAN, NAN, NAN}, {NAN, NAN, NAN}};
    move_between(-5.0f, 0.0f, 0.0f, 5.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &unordered, &out) == 0,
          "box: a NaN box never hits");
    motion.blend = 0.0f;
    check(CCollision_IntersectSegmentBox(&motion, &unit, &out) == 0,
          "box: no hit past a nearest hit at zero");

    Box endless = {{-INFINITY, -INFINITY, -INFINITY}, {INFINITY, INFINITY, INFINITY}};
    move_between(FLT_MAX, -FLT_MAX, FLT_TRUE_MIN, 0.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &endless, &out) == 1 && out == 0.0f,
          "box: endless box holds all");
    Box tiny = {{0.0f, 0.0f, 0.0f}, {FLT_TRUE_MIN, FLT_TRUE_MIN, FLT_TRUE_MIN}};
    move_between(FLT_TRUE_MIN, 0.0f, FLT_TRUE_MIN, 1.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentBox(&motion, &tiny, &out) == 1 && out == 0.0f,
          "box: subnormal extents");
}

static void test_segment_rectangle(void) {
    f32 t;

    for (unsigned i = 0; i < SIZE_COUNT; i++) {
        f32 w = sizes[i][0], h = sizes[i][1];
        CQuatern rect = {0.0f, 0.0f, w, h};

        move_between(-w, 0.0f, h * 0.5f, w, 0.0f, h * 0.5f);
        check(CCollision_IntersectSegmentRectangle(&motion, &rect, &t) == 1 && near(t, 0.5f),
              "rect: x edge");
        move_between(w * 0.5f, 0.0f, 2.0f * h, w * 0.5f, 0.0f, 0.0f);
        check(CCollision_IntersectSegmentRectangle(&motion, &rect, &t) == 1 && near(t, 0.5f),
              "rect: z edge");
        move_between(w, 9.0f, h, 2.0f * w, 9.0f, 2.0f * h);
        check(CCollision_IntersectSegmentRectangle(&motion, &rect, &t) == 1 && t == 0.0f,
              "rect: corner is inside");
        move_between(w + 1.0f, 0.0f, 0.0f, w + 1.0f, 0.0f, h);
        check(CCollision_IntersectSegmentRectangle(&motion, &rect, &t) == 0,
              "rect: parallel outside misses");
    }
    CQuatern unit = {-1.0f, -1.0f, 1.0f, 1.0f};
    move_between(5.0f, 0.0f, 5.0f, 5.0f, 0.0f, 5.0f);
    check(CCollision_IntersectSegmentRectangle(&motion, &unit, &t) == 0,
          "rect: zero segment outside");
    move_between(NAN, 0.0f, NAN, 0.0f, 0.0f, 0.0f);
    check(CCollision_IntersectSegmentRectangle(&motion, &unit, &t) == 0,
          "rect: a NaN start never hits");
}

static s32 cylinder_at(CVector3 center, f32 radius, s32 keep) {
    move_between(0.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f);
    memset(&surface, 0, sizeof surface);
    surface.type = 3;
    return CCollision_TestRayCylinder(&motion, &center, radius, 5.0f, -5.0f, 1, &surface, keep);
}

static void test_cylinder(void) {
    CVector3 ahead = {50.0f, 0.0f, 0.0f};

    check(cylinder_at(ahead, 10.0f, 1) == 1 && near(motion.blend, 0.4f), "cylinder: entry");
    check(cylinder_at(ahead, 10.0f, 0) == 1 && motion.blend == 1.0f && motion.collisionState == 0,
          "cylinder: a probe leaves the motion alone");
    check(cylinder_at(ahead, -10.0f, 1) == 1 && near(motion.blend, 0.4f),
          "cylinder: the radius sign is squared away");
    check(cylinder_at(ahead, 0.0f, 1) == 0, "cylinder: a zero radius never hits");
    check(cylinder_at(ahead, FLT_TRUE_MIN, 1) == 0, "cylinder: a subnormal radius never hits");
    check(cylinder_at(ahead, 1.0e20f, 1) == 0 && motion.blend == 1.0f,
          "cylinder: a huge radius is past the slack");
    check(cylinder_at((CVector3){50.0f, 0.0f, 10.0f}, 10.0f, 1) == 0, "cylinder: a tangent misses");
    check(cylinder_at((CVector3){-50.0f, 0.0f, 0.0f}, 10.0f, 1) == 0,
          "cylinder: behind the motion");
    check(cylinder_at((CVector3){NAN, 0.0f, 0.0f}, 10.0f, 1) == 0,
          "cylinder: a NaN center never hits");
    check(cylinder_at(ahead, NAN, 1) == 0, "cylinder: a NaN radius never hits");
    check(cylinder_at((CVector3){500.0f, 0.0f, 0.0f}, 10.0f, 1) == 0,
          "cylinder: beyond the end of the motion");

    move_between(0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 0.0f);
    check(CCollision_TestRayCylinder(&motion, &ahead, 60.0f, 500.0f, -500.0f, 1, &surface, 1) == 0,
          "cylinder: a vertical motion has no flat direction");
    move_between(0.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f);
    surface.type = 3;
    check(CCollision_TestRayCylinder(&motion, &ahead, 10.0f, -1.0f, -5.0f, 1, &surface, 1) == 0,
          "cylinder: a hit above the top is clipped");
    check(CCollision_TestRayCylinder(&motion, &ahead, 10.0f, -1.0f, -5.0f, 0, &surface, 1) == 1,
          "cylinder: without clipping the same hit counts");
}

static void test_polygons(void) {
    for (unsigned i = 0; i < SIZE_COUNT; i++) {
        f32 w = sizes[i][0], h = sizes[i][1];
        CVector3 point;

        make_wall(0.0f, w, h);
        point = (CVector3){0.0f, h * 0.5f, w * 0.5f};
        check(CCollision_IsPointInsidePolygon(&surface, &point) == 1, "polygon: center is inside");
        point = (CVector3){0.0f, h, w};
        check(CCollision_IsPointInsidePolygon(&surface, &point) == 1,
              "polygon: a corner is inside");
        point = (CVector3){0.0f, h + 1.0f, w * 0.5f};
        check(CCollision_IsPointInsidePolygon(&surface, &point) == 0, "polygon: above is outside");
        check(Plane_TestPointNearPolygon(&surface, &point, 1.0f) == 1,
              "polygon: within one unit of an edge");
        check(Plane_TestPointNearPolygon(&surface, &point, 0.5f) == 0,
              "polygon: farther than the radius");
        check(Plane_TestPointNearPolygon(&surface, &point, 0.0f) == 0,
              "polygon: a zero radius is strict");
        check(Plane_TestPointNearPolygon(&surface, &point, -2.0f) == 0,
              "polygon: a negative radius is strict");

        make_wall(10.0f, w, h);
        move_between(0.0f, h * 0.5f, w * 0.5f, 20.0f, h * 0.5f, w * 0.5f);
        check(CCollision_TestSegmentPolygon(&motion, &surface, 1) == 1 && near(motion.blend, 0.5f),
              "polygon: a segment hits its middle");
        move_between(0.0f, h + 2.0f, w * 0.5f, 20.0f, h + 2.0f, w * 0.5f);
        check(CCollision_TestSegmentPolygon(&motion, &surface, 1) == 0,
              "polygon: a segment passes over");
        check(CCollision_TestOffsetPolygon(&motion, NULL, 2.0f, &surface, 1) == 1,
              "polygon: a swept radius touches");
    }

    /* Corner regions: face types 3 and 4 measure to the edge segment, other types to the edge
     * lines. */
    CVector3 diagonal = {0.0f, -3.0f, -4.0f};
    make_wall(0.0f, 10.0f, 10.0f);
    surface.type = 3;
    check(Plane_TestPointNearPolygon(&surface, &diagonal, 5.0f) == 1,
          "polygon: rounded corner reached");
    check(Plane_TestPointNearPolygon(&surface, &diagonal, 4.9f) == 0,
          "polygon: rounded corner missed");
    surface.type = 1;
    check(Plane_TestPointNearPolygon(&surface, &diagonal, 4.0f) == 1,
          "polygon: square corner reached");
    check(Plane_TestPointNearPolygon(&surface, &diagonal, 3.9f) == 0,
          "polygon: square corner missed");

    surface.vertexCount = 1;
    CVector3 far = {FLT_MAX, -FLT_MAX, NAN};
    check(Plane_TestPointNearPolygon(&surface, &far, 0.0f) == 1,
          "polygon: one vertex is a whole plane");
    check(CCollision_IsPointInsidePolygon(&surface, &far) == 1,
          "polygon: one vertex holds any point");
}

static void test_front_plane(void) {
    f32 fraction;

    make_wall(10.0f, 4.0f, 4.0f);
    move_between(0.0f, 1.0f, 1.0f, 20.0f, 1.0f, 1.0f);
    check(CCollision_IntersectFrontPlaneFraction(&surface, &motion.start, &motion.end, &fraction) ==
                  1 &&
              near(fraction, 0.5f),
          "plane: front face");
    check(CCollision_IntersectFrontPlaneFraction(&surface, &motion.end, &motion.start, &fraction) ==
                  0 &&
              fraction == 1.0f,
          "plane: back face");
    move_between(10.0f, 0.0f, 0.0f, 10.0f, 4.0f, 4.0f);
    check(CCollision_IntersectFrontPlaneFraction(&surface, &motion.start, &motion.end, &fraction) ==
              0,
          "plane: a coplanar segment");
    check(CCollision_IntersectFrontPlaneFraction(&surface, &motion.start, &motion.start,
                                                 &fraction) == 0,
          "plane: a zero segment");
    surface.normal = (CVector3){0.0f, 0.0f, 0.0f};
    move_between(0.0f, 1.0f, 1.0f, 20.0f, 1.0f, 1.0f);
    check(CCollision_TestSegmentPolygon(&motion, &surface, 1) == 0,
          "plane: a zero normal never hits");
    make_wall(10.0f, 4.0f, 4.0f);
    surface.kind = 0;
    fraction = 7.0f;
    check(CCollision_IntersectFrontPlaneFraction(&surface, &motion.start, &motion.end, &fraction) ==
                  0 &&
              fraction == 7.0f,
          "plane: kind zero is no plane");

    /* A surface behind the start is accepted only within the slack of 1.024 units, and never for
     * kind 7 or types 5, 6. */
    make_wall(-1.0f, 4.0f, 4.0f);
    check(CCollision_TestSegmentPolygon(&motion, &surface, 0) == 1, "plane: within the slack");
    surface.kind = 7;
    check(CCollision_TestSegmentPolygon(&motion, &surface, 0) == 0, "plane: kind 7 has no slack");
    surface.kind = 2;
    for (s32 type = 5; type <= 6; type++) {
        surface.type = type;
        check(CCollision_TestSegmentPolygon(&motion, &surface, 0) == 0,
              "plane: types 5 and 6 have no slack");
    }
    make_wall(-1.05f, 4.0f, 4.0f);
    check(CCollision_TestSegmentPolygon(&motion, &surface, 0) == 0, "plane: past the slack");
}

static void test_tick_rates(void) {
    const int rates[] = {1, 37, 984};

    for (unsigned i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        f32 step = 1000.0f / (f32)rates[i];
        int hit_tick = -1;
        f32 impact = 0.0f;

        make_wall(2500.5f, 4.0f, 4.0f);
        for (int tick = 0; tick < 4 * rates[i] && hit_tick < 0; tick++) {
            f32 from = step * (f32)tick;

            move_between(from, 1.0f, 1.0f, from + step, 1.0f, 1.0f);
            if (CCollision_TestSegmentPolygon(&motion, &surface, 1)) {
                hit_tick = tick;
                impact = motion.interpolated.x;
            }
        }
        check(hit_tick == (int)(2500.5f / step),
              "tick rate: the wall is hit on the tick that crosses it");
        check(near(impact, 2500.5f), "tick rate: the impact point does not depend on the rate");
    }
}

static void test_disk_and_nearer(void) {
    CVector3 center = {10.0f, 1.0f, 1.0f};
    CVector3 other = {13.0f, 99.0f, 5.0f};
    CVector3 bad = {NAN, 0.0f, 0.0f};

    check(CCollision_IsPointInsideDisk(NULL, &center, 0.0f, &center) == 1,
          "disk: zero radius at its center");
    check(CCollision_IsPointInsideDisk(NULL, &center, 5.0f, &other) == 1,
          "disk: on the rim, height ignored");
    check(CCollision_IsPointInsideDisk(NULL, &center, -5.0f, &other) == 1,
          "disk: the radius sign is squared away");
    check(CCollision_IsPointInsideDisk(NULL, &center, 4.9f, &other) == 0, "disk: outside");
    check(CCollision_IsPointInsideDisk(NULL, &bad, FLT_MAX, &center) == 0,
          "disk: a NaN center holds nothing");
    check(CCollision_IsPointInsideDisk(NULL, &center, NAN, &center) == 0,
          "disk: a NaN radius holds nothing");

    make_wall(10.0f, 4.0f, 4.0f);
    move_between(0.0f, 1.0f, 1.0f, 20.0f, 1.0f, 1.0f);
    check(CCollision_TestSegmentDisk(&motion, &surface, &center, 0.0f, 1) == 1 &&
              near(motion.blend, 0.5f),
          "disk: a segment through the center");
    move_between(0.0f, 1.0f, 3.0f, 20.0f, 1.0f, 3.0f);
    check(CCollision_TestSegmentDisk(&motion, &surface, &center, 1.0f, 1) == 0,
          "disk: a segment beside the disk");

    BoxContactPolygon polygon;
    memset(&polygon, 0, sizeof polygon);
    move_between(0.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f);
    polygon.t = 0.5f;
    check(CCollision_IsNearerContact(&motion, &polygon) == 1, "nearer: ahead of the nearest hit");
    polygon.t = 1.0f;
    check(CCollision_IsNearerContact(&motion, &polygon) == 0, "nearer: a tie is not nearer");
    polygon.t = -0.01f;
    check(CCollision_IsNearerContact(&motion, &polygon) == 1, "nearer: within the slack");
    polygon.t = -0.011f;
    check(CCollision_IsNearerContact(&motion, &polygon) == 0, "nearer: past the slack");
    polygon.t = 0.0f;
    polygon.kind = 7;
    check(CCollision_IsNearerContact(&motion, &polygon) == 0, "nearer: kind 7 at zero");
    polygon.kind = 0;
    polygon.type = 5;
    check(CCollision_IsNearerContact(&motion, &polygon) == 0, "nearer: type 5 at zero");
    polygon.type = -1;
    check(CCollision_IsNearerContact(&motion, &polygon) == 1, "nearer: a negative type has slack");
}

static void test_plane_helpers(void) {
    CVector3 a = {1.0f, 2.0f, 3.0f};
    CVector3 b = {11.0f, 2.0f, 3.0f};
    CVector3 p = {6.0f, 5.0f, 7.0f};

    check(near(CCollision_DistanceToSegment(&a, &b, &p), 5.0f), "distance: to the middle");
    check(near(CCollision_DistanceToSegment(&a, &a, &b), 10.0f), "distance: a zero length segment");
    p = (CVector3){-2.0f, 6.0f, 3.0f};
    check(near(CCollision_DistanceToSegment(&a, &b, &p), 5.0f), "distance: before the start");
    p = (CVector3){14.0f, 2.0f, 7.0f};
    check(near(CCollision_DistanceToSegment(&a, &b, &p), 5.0f), "distance: past the end");
    p = (CVector3){NAN, 0.0f, 0.0f};
    check(isnan(CCollision_DistanceToSegment(&a, &b, &p)), "distance: NaN stays NaN");
    p = (CVector3){1.0e30f, 0.0f, 0.0f};
    check(CCollision_DistanceToSegment(&a, &a, &p) == 1.0e30f,
          "distance: a square past the range of a float does not overflow");

    make_wall(0.0f, 1.0f, 1.0f);
    surface.vertices[0] = (CVector3){0.0f, 7.0f, 0.0f};
    check(CCollision_GetSurfaceHeight(&surface, 1.0e9f, -1.0e9f) == 7.0f,
          "height: a vertical plane");
    surface.normal = (CVector3){-1.0f, 1.0f, 0.0f};
    check(near(CCollision_GetSurfaceHeight(&surface, 20000.0f, 10984.0f), 20007.0f),
          "height: a 45 degree slope");
    surface.normal.y = FLT_TRUE_MIN;
    check(!isfinite(CCollision_GetSurfaceHeight(&surface, 100.0f, 0.0f)),
          "height: a subnormal normal overflows");

    check(CPlane_GetSlopeAngle(NULL, 0.0f, 0.0f, 1.0f, 1.0f) == 0.0f, "slope: no surface");
    surface.normal = (CVector3){-1.0f, 1.0f, 0.0f};
    check(near(CPlane_GetSlopeAngle(&surface, 0.0f, 0.0f, 10.0f, 0.0f), 0.785398f),
          "slope: uphill");
    check(near(CPlane_GetSlopeAngle(&surface, 10.0f, 0.0f, 0.0f, 0.0f), -0.785398f),
          "slope: downhill");
    check(CPlane_GetSlopeAngle(&surface, 3.0f, 4.0f, 3.0f, 4.0f) == 0.0f,
          "slope: coincident points");

    f32 record[21] = {0};
    check(CCollision_GetContactYaw(record) == 0.0f, "yaw: a zero normal");
    record[18] = FLT_TRUE_MIN;
    check(CCollision_GetContactYaw(record) == 0.0f, "yaw: a subnormal normal");
    record[18] = 1.0f;
    check(near(CCollision_GetContactYaw(record), 1.570796f), "yaw: +x");
    record[18] = -1.0f;
    check(near(CCollision_GetContactYaw(record), -1.570796f), "yaw: -x");

    memset(&motion, 0xFF, sizeof motion);
    CPlane_ResetContact(&motion);
    check(motion.collisionState == 0 && motion.hitActor == NULL && motion.blockValue == -1 &&
              motion.blend == 1.0f,
          "contact: reset");
    CCollision_ResetContactNormal(&motion);
    check(motion.contactNormal.x == 0.0f && motion.contactNormal.y == 0.0f &&
              motion.contactNormal.z == 0.0f,
          "contact: normal cleared");
}

static void test_normals_and_faces(void) {
    static void (*const faces[6])(SurfaceHit *, CVector3 *) = {
        Plane_BuildBoxFace0, Plane_BuildBoxFace1, Plane_BuildBoxFace2,
        Plane_BuildBoxFace3, Plane_BuildBoxFace4, Plane_BuildBoxFace5};

    memset(&surface, 0, sizeof surface);
    surface.vertices[1] = (CVector3){1.0f, 1.0f, 1.0f};
    surface.vertices[2] = (CVector3){2.0f, 2.0f, 2.0f};
    CPlane_BuildTriangleNormal(&surface);
    check(surface.normal.x == 0.0f && surface.normal.y == 0.0f && surface.normal.z == 0.0f,
          "normal: a collinear triangle gives zero, not NaN");

    for (unsigned i = 0; i <= SIZE_COUNT; i++) {
        /* The last round is a box of no size at all. */
        f32 w = i < SIZE_COUNT ? sizes[i][0] : 0.0f, h = i < SIZE_COUNT ? sizes[i][1] : 0.0f;
        f32 d = w;
        CVector3 points[8] = {{0, 0, 0}, {w, 0, 0}, {w, h, 0}, {0, h, 0},
                              {0, 0, d}, {w, 0, d}, {w, h, d}, {0, h, d}};
        CVector3 sum = {0.0f, 0.0f, 0.0f};

        for (unsigned face = 0; face < 6; face++) {
            memset(&surface, 0, sizeof surface);
            faces[face](&surface, points);
            f32 length =
                sqrtf(surface.normal.x * surface.normal.x + surface.normal.y * surface.normal.y +
                      surface.normal.z * surface.normal.z);
            check(surface.vertexCount == 4 && near(length, i < SIZE_COUNT ? 1.0f : 0.0f),
                  "face: unit or zero normal");
            sum.x += surface.normal.x;
            sum.y += surface.normal.y;
            sum.z += surface.normal.z;
        }
        check(near(sum.x, 0.0f) && near(sum.y, 0.0f) && near(sum.z, 0.0f),
              "face: the six normals cancel");
    }

    float source[6] = {NAN, INFINITY, -INFINITY, FLT_TRUE_MIN, -0.0f, FLT_MAX};
    float expanded[24];
    const int map[24] = {0, 1, 2, 3, 1, 2, 3, 1, 5, 0, 1, 5, 0, 4, 2, 3, 4, 2, 3, 4, 5, 0, 4, 5};
    CCollision_ExpandBoxCoordinates(source, expanded);
    bool same = true;
    for (int i = 0; i < 24; i++) {
        u32 got;
        u32 want;

        memcpy(&got, &expanded[i], sizeof got);
        memcpy(&want, &source[map[i]], sizeof want);
        same = same && got == want;
    }
    check(same, "expand: hostile floats are copied bit for bit");
}

static void test_motion_records(void) {
    memset(&motion, 0, sizeof motion);
    CCollision_SetSweepRange(&motion, 1.0f, -3.0f, 5.0f, 2.0f);
    check(motion.radius == -3.0f && near(motion.sweepExtentLast, 6.024f),
          "sweep: the higher bound plus the margin");
    CCollision_SetSweepRange(&motion, 9.0f, 0.0f, 5.0f, 0.0f);
    check(near(motion.sweepExtentLast, 10.024f), "sweep: swapped bounds");
    CCollision_SetSweepRange(&motion, NAN, 0.0f, 5.0f, 0.0f);
    check(isnan(motion.sweepExtentLast), "sweep: a NaN low bound is kept");
    CCollision_SetUniformSweepExtent(&motion, -1.0f);
    check(motion.bottom == 0.0f && motion.radius == -1.0f && motion.height == -1.0f &&
              motion.sweepExtentLast == -1.0f,
          "sweep: uniform extent");

    static CollisionResult result;
    static LevelActor actor;
    int model = 0;

    g_collisionCurrentActor = &result;
    for (s32 state = -1; state <= 10; state++) {
        bool needs_actor = state >= 7 && state <= 9;

        memset(&motion, 0, sizeof motion);
        actor.model = &model;
        motion.collisionState = state;
        motion.hitActor = needs_actor ? &actor : NULL;
        motion.interpolated = (CVector3){(f32)state, 1.0f, 2.0f};
        memset(&result, 0, sizeof result);
        CCollision_StoreContactResult(&motion);
        check(result.kind == state && result.point.x == (f32)state,
              "result: every state stores its point");
    }

    MotionContactResult contact = {0, 0.0f, 0, 0, 0};
    motion.flags = 0xFFFFFFFFu;
    CCollision_UpdateSurfaceResponseFlags(&motion, &contact);
    check(motion.flags == 0xFFFFF1FFu, "flags: response bits cleared");
    contact.flags = (s32)0xE0000000u;
    CCollision_UpdateSurfaceResponseFlags(&motion, &contact);
    check((motion.flags & 0xE00u) == 0x200u, "flags: the first response bit wins");
    contact.flags = (s32)0x80000000u;
    CCollision_UpdateSurfaceResponseFlags(&motion, &contact);
    check((motion.flags & 0xE00u) == 0x800u, "flags: the sign bit");

    motion.flags = 0x3000u;
    contact.material = 8;
    CCollision_UpdateMaterialFlags(&motion, &contact);
    check(motion.flags == 0x11000u, "flags: material 8");
    motion.flags = 0x4000u;
    contact.material = 7;
    CCollision_UpdateMaterialFlags(&motion, &contact);
    check(motion.flags == 0xC000u, "flags: material 7");
    motion.flags = 0x38000u;
    contact.material = -1;
    CCollision_UpdateMaterialFlags(&motion, &contact);
    check(motion.flags == 0u, "flags: an idle motion drops its material bits");

    static CCollisionInfo2_t settings;
    const f32 friction[] = {0.25f, 1.0f, 2.0f};
    const f32 kept[] = {0.75f, 0.0f, 0.0f};
    for (unsigned i = 0; i < 3; i++) {
        make_wall(0.0f, 1.0f, 1.0f);
        move_between(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f);
        motion.motionSettings = &settings;
        motion.orientation = (CVector3){4.0f, 4.0f, 4.0f};
        settings.GroundFriction = friction[i];
        surface.normal = (CVector3){0.0f, 1.0f, 0.0f};
        CCollision_ProjectSegmentOntoSurface(&motion, &surface);
        check(near(motion.orientation.x, 4.0f * kept[i]) && isfinite(motion.end.x),
              "surface: friction fade");
    }
}

int main(void) {
    test_segment_box();
    test_segment_rectangle();
    test_cylinder();
    test_polygons();
    test_front_plane();
    test_tick_rates();
    test_disk_and_nearer();
    test_plane_helpers();
    test_normals_and_faces();
    test_motion_records();
    printf("world_collision_stress: %u checks ok\n", checks);
    return 0;
}
