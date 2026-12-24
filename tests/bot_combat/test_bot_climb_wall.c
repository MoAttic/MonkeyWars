/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A wall keeps what its model part says about it: a part marked for climbing is a wall to climb, so a bot can leave the foot
 * of a ladder, a plain part is a plain wall, and only a double sided part stops a body from behind. */
#include "ANIM/RAY180.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/PROPGEOMETRY.H"
#include "TYPES.H"
#include "assets/pack_model.h"
#include "test_check.h"

#include <string.h>

extern CVector3 g_collisionTraceViewUpVector;
extern void PolyCol_TraceMeshPart(ContextB0 *context, void *mesh, u32 index);
extern void Graphu64_ComputeViewMatrix(MatrixF *matrix, CVector3 *eye, CVector3 *target, CVector3 *up);

enum { PLAIN_WALL = 3, CLIMB_WALL = 4, DOUBLE_SIDED = 0x4, CLIMBABLE = 0x10000000, CLIMBABLE_METAL = 0x30000000,
    IN_WATER = 0x1000 };

static ActorMotion ray;

/** Sweeps a point through a wall in the plane z = 0, from in front or from behind, and gives the kind of wall it met. */
static s32 sweep(u32 partFlags, f32 from, u32 motionFlags)
{
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static R_Vertex vertices[3] = {
        {.position = {-100.0f, -100.0f, 0.0f}}, {.position = {100.0f, -100.0f, 0.0f}}, {.position = {0.0f, 100.0f, 0.0f}}};
    static uint16_t indices[3] = {2, 1, 0};
    /* The importer writes every material double sided, so the part has to say which walls are. */
    static R_MaterialDef material = {.cull_mode = PACK_CULL_NONE};
    static CCollisionInfo2_t settings = {.WallBehavior = 1};
    Pack_ModelPart part = {.index_count = 3, .flags = partFlags};
    Pack_Model model = {.vertices = vertices, .vertex_count = 3, .indices = indices, .index_count = 3, .parts = &part,
        .part_count = 1, .materials = &material, .material_count = 1};
    PlacedProp prop;
    ContextB0 context;

    memset(&prop, 0, sizeof prop);
    memcpy(prop.matrix, identity, sizeof identity);
    memset(&ray, 0, sizeof ray);
    ray.motionSettings = &settings;
    ray.flags = motionFlags;
    ray.start.z = from;
    ray.end.z = -from;
    ray.velocity.z = -2.0f * from;
    ray.distance = 20.0f;
    ray.blend = 1.0f;
    memset(&context, 0, sizeof context);
    context.ray = &ray;
    context.element = &prop;
    context.reach = ray.distance;
    context.segments = 1;
    Graphu64_ComputeViewMatrix(&context.transform, &ray.start, &ray.end, &g_collisionTraceViewUpVector);
    PolyCol_TraceMeshPart(&context, &model, 0);
    return ray.collisionState;
}

int main(void)
{
    Test_Check(sweep(0, 10.0f, 0) == PLAIN_WALL, "a plain part is a plain wall");
    Test_Check(sweep(CLIMBABLE, 10.0f, 0) == CLIMB_WALL, "a part marked for climbing is a wall to climb");
    Test_Check(sweep(CLIMBABLE, 10.0f, IN_WATER) == PLAIN_WALL, "a body in water does not climb");
    Test_Check(sweep(CLIMBABLE_METAL, 10.0f, 0) == CLIMB_WALL && ray.contactValue == CLIMBABLE_METAL,
        "the contact keeps the surface of the part");
    Test_Check(sweep(0, -10.0f, 0) == 0, "a single sided part lets a body through from behind");
    Test_Check(sweep(DOUBLE_SIDED, -10.0f, 0) == PLAIN_WALL, "a double sided part stops it from behind too");
    puts("bot_climb_wall: ok");
    return 0;
}
