/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the segment against box and rectangle, cylinder, disk, segment distance and plane
 * height and slope tests: zero length segments, grazing hits, parallel moves, boundary endpoints
 * and large finite coordinates. */
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

extern s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out);
extern s32 CCollision_IntersectSegmentRectangle(ActorMotion *ray, CQuatern *rect, f32 *t);
extern s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top,
                                      f32 bottom, s32 clip, SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestSegmentDisk(ActorMotion *ray, SurfaceHit *poly, CVector3 *point,
                                      f32 radius, s32 keep);
extern f32 CCollision_DistanceToSegment(CVector3 *a, CVector3 *b, CVector3 *p);
extern f32 CCollision_GetSurfaceHeight(SurfaceHit *query, f32 x, f32 z);
extern f32 CPlane_GetSlopeAngle(SurfaceHit *p, f32 x0, f32 z0, f32 x1, f32 z1);

#define QUARTER_PI 0.7853982f
#define RADIUS 10.0f

static ActorMotion motion;
static SurfaceHit surface;

static bool near(f32 value, f32 expected) {
    return fabsf(value - expected) < 0.001f;
}

/* A move from start to end with no contact yet. */
static void start_motion(CVector3 start, CVector3 end) {
    memset(&motion, 0, sizeof motion);
    memset(&surface, 0, sizeof surface);
    motion.start = start;
    motion.end = end;
    motion.velocity.x = end.x - start.x;
    motion.velocity.y = end.y - start.y;
    motion.velocity.z = end.z - start.z;
    motion.distance =
        sqrtf(motion.velocity.x * motion.velocity.x + motion.velocity.y * motion.velocity.y +
              motion.velocity.z * motion.velocity.z);
    motion.blend = 1.0f;
}

/* The parameter of the hit on the box from -1 to 1 on each axis, or -2 on a miss. */
static f32 box_hit(CVector3 start, CVector3 end) {
    Box box = {{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}};
    f32 t = 0.0f;

    start_motion(start, end);
    return CCollision_IntersectSegmentBox(&motion, &box, &t) != 0 ? t : -2.0f;
}

static void test_segment_box(void) {
    CVector3 origin = {0.0f, 0.0f, 0.0f};
    CVector3 corner = {1.0f, 1.0f, 1.0f};
    CVector3 left = {-3.0f, 0.0f, 0.0f};
    CVector3 right = {3.0f, 0.0f, 0.0f};

    Test_Check(box_hit(origin, origin) == 0.0f, "a zero length segment inside the box hits");
    Test_Check(box_hit(corner, corner) == 0.0f, "a point on a corner is inside the box");
    Test_Check(box_hit(left, left) == -2.0f, "a zero length segment outside the box misses");
    Test_Check(near(box_hit(left, right), 1.0f / 3.0f), "a move along x enters the near face");
    Test_Check(near(box_hit(right, left), 1.0f / 3.0f), "the move back enters the other face");
    Test_Check(
        near(box_hit((CVector3){0.0f, -3.0f, 0.0f}, (CVector3){0.0f, 3.0f, 0.0f}), 1.0f / 3.0f),
        "a move along y enters");
    Test_Check(
        near(box_hit((CVector3){0.0f, 0.0f, 3.0f}, (CVector3){0.0f, 0.0f, -3.0f}), 1.0f / 3.0f),
        "a move along z enters");
    Test_Check(
        near(box_hit((CVector3){-3.0f, 1.0f, 0.0f}, (CVector3){3.0f, 1.0f, 0.0f}), 1.0f / 3.0f),
        "a move that grazes the plane of a face hits");
    Test_Check(box_hit((CVector3){-3.0f, 1.001f, 0.0f}, (CVector3){3.0f, 1.001f, 0.0f}) == -2.0f,
               "a parallel move just above the box misses");
    Test_Check(box_hit(left, (CVector3){-1.0f, 0.0f, 0.0f}) == -2.0f,
               "a move that only ends on the face is not nearer than the whole move");
    Test_Check(box_hit(left, (CVector3){-2.0f, 0.0f, 0.0f}) == -2.0f,
               "a move that stops short of the box misses");

    Box far_box = {{1.0e15f, -1.0e15f, -1.0e15f}, {2.0e15f, 1.0e15f, 1.0e15f}};
    f32 t = 0.0f;
    start_motion(origin, (CVector3){4.0e15f, 0.0f, 0.0f});
    Test_Check(CCollision_IntersectSegmentBox(&motion, &far_box, &t) == 1 && near(t, 0.25f),
               "large finite coordinates keep the parameter");
    motion.blend = 0.2f;
    Test_Check(CCollision_IntersectSegmentBox(&motion, &far_box, &t) == 0,
               "a box past the nearest hit is rejected");
}

/* The parameter of the hit on the rectangle from -1 to 1 in x and z, or -2 on a miss. */
static f32 rectangle_hit(CVector3 start, CVector3 end) {
    CQuatern rect = {-1.0f, -1.0f, 1.0f, 1.0f};
    f32 t = 0.0f;

    start_motion(start, end);
    return CCollision_IntersectSegmentRectangle(&motion, &rect, &t) != 0 ? t : -2.0f;
}

static void test_segment_rectangle(void) {
    CVector3 left = {-3.0f, 50.0f, 0.0f};
    CVector3 edge = {1.0f, -50.0f, 1.0f};

    Test_Check(rectangle_hit(edge, edge) == 0.0f, "a point on the corner is inside at any height");
    Test_Check(rectangle_hit(left, left) == -2.0f, "a zero length segment outside misses");
    Test_Check(near(rectangle_hit(left, (CVector3){3.0f, 50.0f, 0.0f}), 1.0f / 3.0f),
               "a move along x enters");
    Test_Check(near(rectangle_hit((CVector3){0.0f, 0.0f, 3.0f}, (CVector3){0.0f, 0.0f, -3.0f}),
                    1.0f / 3.0f),
               "a move along z enters");
    Test_Check(near(rectangle_hit((CVector3){-3.0f, 0.0f, 1.0f}, (CVector3){3.0f, 0.0f, 1.0f}),
                    1.0f / 3.0f),
               "a move that grazes an edge hits");
    Test_Check(rectangle_hit((CVector3){-3.0f, 0.0f, 1.001f}, (CVector3){3.0f, 0.0f, 1.001f}) ==
                   -2.0f,
               "a parallel move beside the rectangle misses");
    Test_Check(rectangle_hit(left, (CVector3){-1.0f, 50.0f, 0.0f}) == -2.0f,
               "a move that only ends on the edge misses");
}

/* Tests a move from start to end against an upright cylinder from y -5 to 5. */
static s32 cylinder_hit(CVector3 start, CVector3 end, CVector3 center) {
    start_motion(start, end);
    surface.kind = 2;
    surface.type = 3;
    return CCollision_TestRayCylinder(&motion, &center, RADIUS, 5.0f, -5.0f, 1, &surface, 1);
}

static void test_ray_cylinder(void) {
    CVector3 origin = {0.0f, 0.0f, 0.0f};
    CVector3 ahead = {100.0f, 0.0f, 0.0f};
    CVector3 center = {50.0f, 0.0f, 0.0f};

    Test_Check(cylinder_hit(origin, origin, center) == 0, "a zero length move misses");
    Test_Check(cylinder_hit(origin, (CVector3){0.0f, 100.0f, 0.0f}, center) == 0,
               "a move parallel to the axis misses");
    Test_Check(cylinder_hit(origin, (CVector3){-100.0f, 0.0f, 0.0f}, center) == 0,
               "a cylinder behind the move is missed");
    Test_Check(cylinder_hit(origin, ahead, (CVector3){50.0f, 0.0f, RADIUS}) == 0,
               "a tangent move misses");
    Test_Check(cylinder_hit(origin, ahead, (CVector3){50.0f, 0.0f, 9.99f}) == 1 &&
                   motion.blend > 0.49f && motion.blend < 0.5f,
               "a move just inside the radius grazes the side");

    CVector3 top = {0.0f, 5.0f, 0.0f};
    CVector3 top_end = {100.0f, 5.0f, 0.0f};
    Test_Check(cylinder_hit(top, top_end, center) == 1 && near(motion.blend, 0.4f),
               "a hit at the top height counts");
    top.y = top_end.y = -5.0f;
    Test_Check(cylinder_hit(top, top_end, center) == 1, "a hit at the bottom height counts");
    top.y = top_end.y = 5.001f;
    Test_Check(cylinder_hit(top, top_end, center) == 0, "a hit above the top is dropped");
    Test_Check(CCollision_TestRayCylinder(&motion, &center, RADIUS, 5.0f, -5.0f, 0, &surface, 0) ==
                       1 &&
                   motion.blend == 1.0f && motion.collisionState == 0,
               "without the height clip the same move hits, and is not kept");

    Test_Check(cylinder_hit(origin, ahead, center) == 1, "the move hits");
    f32 first = motion.blend;
    start_motion(origin, ahead);
    motion.blend = first;
    surface.kind = 2;
    Test_Check(CCollision_TestRayCylinder(&motion, &center, RADIUS, 5.0f, -5.0f, 1, &surface, 1) ==
                   0,
               "a hit no nearer than the nearest one is rejected");

    start_motion(origin, ahead);
    surface.kind = 7;
    CVector3 close = {RADIUS - 0.5f, 0.0f, 0.0f};
    Test_Check(CCollision_TestRayCylinder(&motion, &close, RADIUS, 5.0f, -5.0f, 1, &surface, 1) ==
                   0,
               "kind 7 takes no slack behind the start");

    Test_Check(cylinder_hit(origin, (CVector3){1.0e15f, 0.0f, 0.0f},
                            (CVector3){5.0e14f, 0.0f, 0.0f}) == 1 &&
                   near(motion.blend, 0.5f),
               "a long move keeps the parameter");
}

/* Tests a move from the origin to end against the plane x = at, facing back along x, within a disk
 * around (at, 0, z). */
static s32 disk_hit(f32 at, CVector3 end, f32 z) {
    CVector3 point = {at, 0.0f, z};

    start_motion((CVector3){0.0f, 0.0f, 0.0f}, end);
    surface.kind = 2;
    surface.type = 1;
    surface.vertices[0].x = at;
    surface.normal.x = -1.0f;
    return CCollision_TestSegmentDisk(&motion, &surface, &point, RADIUS, 1);
}

static void test_segment_disk(void) {
    CVector3 ahead = {100.0f, 0.0f, 0.0f};

    Test_Check(disk_hit(40.0f, ahead, 0.0f) == 1 && near(motion.blend, 0.4f) &&
                   near(motion.interpolated.x, 40.0f),
               "a move hits the disk");
    Test_Check(disk_hit(40.0f, ahead, RADIUS) == 1, "the rim of the disk counts");
    Test_Check(disk_hit(40.0f, ahead, RADIUS + 0.001f) == 0, "a hit past the rim misses");
    Test_Check(disk_hit(40.0f, (CVector3){0.0f, 0.0f, 0.0f}, 0.0f) == 0,
               "a zero length move misses");
    Test_Check(disk_hit(40.0f, (CVector3){0.0f, 0.0f, 100.0f}, 0.0f) == 0,
               "a move parallel to the plane misses");
    Test_Check(disk_hit(40.0f, (CVector3){-100.0f, 0.0f, 0.0f}, 0.0f) == 0,
               "a move away from the face misses");
    Test_Check(disk_hit(100.0f, ahead, 0.0f) == 0, "a move that only ends on the plane misses");
    Test_Check(disk_hit(-1.0f, ahead, 0.0f) == 1 && near(motion.blend, -0.01f),
               "a plane 1 unit behind the start is within the slack");
    Test_Check(disk_hit(-1.05f, ahead, 0.0f) == 0, "a plane 1.05 units behind is past it");

    CVector3 point = {40.0f, 0.0f, 0.0f};
    (void)disk_hit(40.0f, ahead, 0.0f);
    motion.blend = 1.0f;
    surface.kind = 0;
    Test_Check(CCollision_TestSegmentDisk(&motion, &surface, &point, RADIUS, 1) == 0,
               "kind 0 is never hit");
}

static void test_segment_distance(void) {
    CVector3 a = {0.0f, 0.0f, 0.0f};
    CVector3 b = {10.0f, 0.0f, 0.0f};
    CVector3 beside = {5.0f, 3.0f, 4.0f};
    CVector3 before = {-3.0f, 4.0f, 0.0f};
    CVector3 after = {13.0f, 0.0f, 4.0f};

    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &beside), 5.0f), "beside the segment");
    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &before), 5.0f), "before the start");
    Test_Check(near(CCollision_DistanceToSegment(&a, &b, &after), 5.0f), "after the end");
    Test_Check(CCollision_DistanceToSegment(&a, &b, &b) == 0.0f, "on the end point");
    Test_Check(near(CCollision_DistanceToSegment(&a, &a, &before), 5.0f),
               "a zero length segment is a point");

    CVector3 wide = {1.0e15f, 0.0f, 0.0f};
    CVector3 high = {5.0e14f, 1.0e15f, 0.0f};
    f32 distance = CCollision_DistanceToSegment(&a, &wide, &high);
    Test_Check(fabsf(distance / 1.0e15f - 1.0f) < 0.001f, "large finite coordinates stay finite");
}

static void test_plane(void) {
    /* The ramp y = x through the origin. */
    SurfaceHit ramp = {0};
    ramp.normal.x = -0.70710677f;
    ramp.normal.y = 0.70710677f;

    Test_Check(near(CCollision_GetSurfaceHeight(&ramp, 3.0f, 7.0f), 3.0f), "the ramp height");
    Test_Check(near(CPlane_GetSlopeAngle(&ramp, 0.0f, 0.0f, 1.0f, 0.0f), QUARTER_PI),
               "uphill is positive");
    Test_Check(near(CPlane_GetSlopeAngle(&ramp, 1.0f, 0.0f, 0.0f, 0.0f), -QUARTER_PI),
               "downhill is negative");
    Test_Check(near(CPlane_GetSlopeAngle(&ramp, 0.0f, 0.0f, 0.0f, 1.0f), 0.0f),
               "across the ramp is level");
    Test_Check(CPlane_GetSlopeAngle(&ramp, 2.0f, 2.0f, 2.0f, 2.0f) == 0.0f,
               "equal points have no slope");
    Test_Check(near(CPlane_GetSlopeAngle(&ramp, 0.0f, 0.0f, 1.0e15f, 0.0f), QUARTER_PI),
               "a long run keeps the slope");
    Test_Check(CPlane_GetSlopeAngle(NULL, 0.0f, 0.0f, 1.0f, 0.0f) == 0.0f, "no plane is level");

    SurfaceHit wall = {0};
    wall.normal.x = 1.0f;
    wall.vertices[0].y = 6.0f;
    Test_Check(CCollision_GetSurfaceHeight(&wall, 100.0f, -100.0f) == 6.0f,
               "a vertical plane has the height of its first corner");
    Test_Check(near(CPlane_GetSlopeAngle(&wall, 0.0f, 0.0f, 1.0f, 1.0f), 0.0f),
               "a vertical plane has no slope");
}

int main(void) {
    test_segment_box();
    test_segment_rectangle();
    test_ray_cylinder();
    test_segment_disk();
    test_segment_distance();
    test_plane();
    puts("collision_primitives: ok");
    return 0;
}
