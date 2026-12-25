/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A motion that starts a little past a surface still hits it, within a slack of 0.1 * 10.24 units. The offset polygon test
 * reads entry 0 of the slack table. The cylinder test reads entry 1 to scale its direction and entry 2 for its slack. Both
 * run over the table the game ships, so a sanitizer build reports a table that is too short. */
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

#define LENGTH 100.0f
#define RADIUS 10.0f

extern s32 CCollision_TestOffsetPolygon(ActorMotion *ray, CVector3 *offset, f32 radius, SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top, f32 bottom, s32 clip,
                                      SurfaceHit *poly, s32 keep);

_Static_assert(sizeof g_collisionSlackThresholdFactors_de == 3 * sizeof(f32), "the slack table has three entries");

static ActorMotion motion;
static SurfaceHit surface;

/* A move of LENGTH units along x from the origin, with no contact yet. */
static void start_motion(void)
{
    memset(&motion, 0, sizeof motion);
    memset(&surface, 0, sizeof surface);
    motion.end.x = motion.velocity.x = motion.distance = LENGTH;
    motion.blend = 1.0f;
    surface.kind = 2;
}

/* Tests the motion against a wall that faces it at x. */
static s32 hit_wall(f32 x)
{
    start_motion();
    surface.type = 1;
    surface.vertexCount = 1;
    surface.vertices[0].x = x;
    surface.normal.x = -1.0f;
    return CCollision_TestOffsetPolygon(&motion, NULL, 0.0f, &surface, 1);
}

/* Tests the motion against an upright cylinder whose axis is at x. */
static s32 hit_cylinder(f32 x)
{
    CVector3 center = {x, 0.0f, 0.0f};

    start_motion();
    surface.type = 3;
    return CCollision_TestRayCylinder(&motion, &center, RADIUS, 5.0f, -5.0f, 1, &surface, 1);
}

static bool near(f32 value, f32 expected)
{
    return fabsf(value - expected) < 0.001f;
}

int main(void)
{
    Test_Check(g_collisionSlackThresholdFactors_de[0] == 10.24f, "entry 0 is the slack factor of an offset polygon");
    Test_Check(g_collisionSlackThresholdFactors_de[1] == 1.0f, "entry 1 is one");
    Test_Check(g_collisionSlackThresholdFactors_de[2] == 10.24f, "entry 2 is the slack factor of a cylinder");

    Test_Check(hit_wall(40.0f) == 1 && near(motion.blend, 0.4f) && near(motion.interpolated.x, 40.0f),
               "a motion hits the wall ahead of it");
    Test_Check(hit_wall(-1.0f) == 1 && near(motion.blend, -0.01f), "a wall 1 unit behind the start is within the slack");
    Test_Check(hit_wall(-1.05f) == 0 && motion.blend == 1.0f, "a wall 1.05 units behind the start is past the slack");

    Test_Check(hit_cylinder(50.0f) == 1, "a motion hits the cylinder ahead of it");
    Test_Check(near(motion.blend, 0.4f) && near(motion.interpolated.x, 40.0f),
               "the hit is where the motion meets the cylinder");
    Test_Check(near(motion.normal.x, -RADIUS) && motion.contactCount == 1 && motion.collisionState == 3,
               "the motion keeps the cylinder as its contact");
    Test_Check(hit_cylinder(RADIUS - 1.0f) == 1 && near(motion.blend, -0.01f),
               "a start 1 unit inside the cylinder is within the slack");
    Test_Check(hit_cylinder(RADIUS - 1.05f) == 0 && motion.blend == 1.0f,
               "a start 1.05 units inside the cylinder is past the slack");
    /* A motion of no length, a wall that faces away and a surface of no kind are never hit. */
    start_motion();
    surface.type = 1;
    surface.vertexCount = 1;
    surface.normal.x = -1.0f;
    motion.end.x = 0.0f;
    Test_Check(CCollision_TestOffsetPolygon(&motion, NULL, 0.0f, &surface, 1) == 0 && motion.blend == 1.0f,
               "a motion of no length hits nothing");
    motion.end.x = LENGTH;
    surface.vertices[0].x = 40.0f;
    surface.normal.x = 1.0f;
    Test_Check(CCollision_TestOffsetPolygon(&motion, NULL, 0.0f, &surface, 1) == 0 && motion.blend == 1.0f,
               "a wall that faces away is not hit");
    surface.normal.x = -1.0f;
    surface.kind = 0;
    Test_Check(CCollision_TestOffsetPolygon(&motion, NULL, 0.0f, &surface, 1) == 0 && motion.blend == 1.0f,
               "a surface of no kind is not hit");
    Test_Check(hit_cylinder(__builtin_nanf("")) == 0 && motion.blend == 1.0f, "a cylinder that is nowhere is not hit");
    puts("collision_slack: ok");
    return 0;
}
