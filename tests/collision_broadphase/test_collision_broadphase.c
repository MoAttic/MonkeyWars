/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The broadphase of a sweep drops no triangle that the exact test would have taken. Random meshes, slivers among them, meet sweeps
 * of every shape of body, dry and in water. Each sweep runs as the game runs it and again over every triangle with a box that holds
 * the whole world, and both must leave the same motion, byte for byte. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ANIM/RAY180.H"
#include "ANIM/COLLISION_TRACE.H"
#include "ANIM/CPLANE_RESETCONTACT.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/PROPGEOMETRY.H"
#include "ENGINE/UNICOL/BROADPHASE.H"
#include "assets/pack_model.h"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "test_check.h"

extern void CPlane_ResetContact(ActorMotion *motion);
extern void CCollision_SetUniformSweepExtent(ActorMotion *motion, float extent);
extern void CCollision_SetSweepRange(ActorMotion *range, f32 low, f32 count, f32 high, f32 extra);
extern void Graphu64_MultiplyAffineMatrices(void *out, void *a, void *b);
extern CVector3 g_collisionTraceViewUpVector;

enum { SWEEPS = 12000, TRIANGLES = 24, DOUBLE_SIDED = 0x4, CLIMBABLE = 0x10000000, WATER_TOP = 0x8, WATER_KIND = 7, WALL_KIND = 2 };

static uint32_t s_state = 2463534242u;

static float roll(float low, float high) {
    s_state ^= s_state << 13U;
    s_state ^= s_state >> 17U;
    s_state ^= s_state << 5U;
    return low + (high - low) * ((float)(s_state >> 8U) / 16777216.0f);
}

static bool chance(float share) {
    return roll(0.0f, 1.0f) < share;
}

static R_Vertex s_vertices[TRIANGLES * 3];
static uint16_t s_indices[TRIANGLES * 3];
static Pack_ModelPart s_part;
static Pack_Model s_model = {.vertices = s_vertices, .vertex_count = TRIANGLES * 3, .indices = s_indices,
                             .index_count = TRIANGLES * 3, .parts = &s_part, .part_count = 1};
static PlacedProp s_prop;
static CCollisionInfo2_t s_settings;

/* Triangles of every size around the path, one in four a sliver, and a turned and scaled prop that holds them. */
static void make_mesh(CVector3 middle) {
    const float turn = roll(-3.2f, 3.2f), tilt = chance(0.5f) ? 0.0f : roll(-0.6f, 0.6f), scale = roll(0.5f, 2.0f);
    const float c = cosf(turn), s = sinf(turn), ct = cosf(tilt), st = sinf(tilt);
    const float matrix[16] = {c * scale, 0, -s * scale, 0, s * st * scale, ct * scale, c * st * scale, 0,
                              s * ct * scale, -st * scale, c * ct * scale, 0, middle.x, middle.y, middle.z, 1};
    memcpy(s_prop.matrix, matrix, sizeof matrix);
    for (int i = 0; i < TRIANGLES; ++i) {
        const float size = powf(10.0f, roll(0.0f, 3.2f));
        const float spread = powf(10.0f, roll(0.5f, 2.6f));
        float *const corners[3] = {s_vertices[3 * i].position, s_vertices[3 * i + 1].position, s_vertices[3 * i + 2].position};
        const bool sliver = chance(0.25f);
        const float along = roll(0.0f, 1.0f), thin = powf(10.0f, roll(-5.0f, -1.0f));
        for (int axis = 0; axis < 3; ++axis) {
            const float flat = axis == 1 && chance(0.4f) ? 0.02f : 1.0f;
            corners[0][axis] = roll(-spread, spread);
            corners[1][axis] = corners[0][axis] + roll(-size, size) * flat;
            corners[2][axis] = sliver ? corners[0][axis] + (corners[1][axis] - corners[0][axis]) * along + roll(-thin, thin)
                                      : corners[0][axis] + roll(-size, size) * flat;
        }
        for (int corner = 0; corner < 3; ++corner) {
            s_indices[3 * i + corner] = (uint16_t)(3 * i + corner);
        }
    }
    s_part = (Pack_ModelPart){.index_count = TRIANGLES * 3, .flags = (chance(0.5f) ? DOUBLE_SIDED : 0u) | (chance(0.3f) ? CLIMBABLE : 0u)};
}

static ActorMotion make_motion(void) {
    ActorMotion motion;
    const float far = chance(0.3f) ? 20000.0f : 500.0f;
    const float length = chance(0.3f) ? roll(500.0f, 5000.0f) : powf(10.0f, roll(-2.0f, 2.0f));
    memset(&motion, 0, sizeof motion);
    CPlane_ResetContact(&motion);
    motion.motionSettings = &s_settings;
    s_settings.dwFlags = WATER_TOP;
    s_settings.WallBehavior = s_settings.GroundBehavior = 1;
    s_settings.WaterFriction = 0.5f;
    motion.start = (CVector3){roll(-far, far), roll(-far, far), roll(-far, far)};
    motion.end = (CVector3){motion.start.x + roll(-length, length), motion.start.y + (chance(0.5f) ? 0.0f : roll(-length, length)),
                            motion.start.z + roll(-length, length)};
    motion.velocity = (CVector3){motion.end.x - motion.start.x, motion.end.y - motion.start.y, motion.end.z - motion.start.z};
    motion.distance = sqrtf(motion.velocity.x * motion.velocity.x + motion.velocity.y * motion.velocity.y +
                            motion.velocity.z * motion.velocity.z);
    motion.heightMargin = roll(-20.0f, 20.0f);
    if (chance(0.3f)) {
        CCollision_SetUniformSweepExtent(&motion, chance(0.5f) ? 0.0f : roll(1.0f, 80.0f)); /* a point or a ball */
    } else {
        CCollision_SetSweepRange(&motion, roll(5.0f, 40.0f), roll(5.0f, 40.0f), roll(1.0f, 200.0f), 0.0f);
    }
    return motion;
}

/* The corner in the view along the sweep, with no care for cost. */
static CVector3 view_of(const ContextB0 *context, const float *p) {
    CVector3 out;
    float *const to = &out.x;
    for (int axis = 0; axis < 3; ++axis) {
        to[axis] = context->transform.m[0][axis] * p[0] + context->transform.m[1][axis] * p[1] + context->transform.m[2][axis] * p[2] +
                   context->transform.m[3][axis];
    }
    return out;
}

/* Whether all corners lie past one side of the sweep, as the cartridge clips them. */
static bool clipped(const CVector3 *view, float extent, float reach) {
    unsigned past = ~0u;
    for (int i = 0; i < 3; ++i) {
        unsigned sides = (view[i].x > extent ? 1u : 0u) | (view[i].x < -extent ? 2u : 0u);
        sides |= (view[i].y > extent ? 4u : 0u) | (view[i].y < -extent ? 8u : 0u);
        sides |= (view[i].z > extent ? 16u : 0u) | (view[i].z < -reach ? 32u : 0u);
        past &= sides;
    }
    return past != 0u;
}

/* Sends every triangle that the clip leaves to the exact test. Counts them, and those the broadphase could have dropped. */
static void trace_plainly(ContextB0 *context, int *tested, int *dropped) {
    const ActorMotion *ray = context->ray;
    const BroadBox box = context->touchable;
    for (int axis = 0; axis < 3; ++axis) {
        context->touchable.low[axis] = -INFINITY;
        context->touchable.high[axis] = INFINITY;
    }
    context->flags = s_part.flags;
    const bool both = (s_part.flags & DOUBLE_SIDED) != 0u || context->kind == WATER_KIND;
    for (int i = 0; i < TRIANGLES; ++i) {
        CollisionVertex vertices[3];
        CVector3 view[3], world[3];
        for (int corner = 0; corner < 3; ++corner) {
            float *const position = s_vertices[3 * i + corner].position;
            view[corner] = view_of(context, position);
            vertices[corner] = (CollisionVertex){view[corner].x, view[corner].y, view[corner].z, position};
            Graphu64_TransformPoint(s_prop.matrix, position, &world[corner]);
        }
        if (clipped(view, ray->sweepExtentLast, context->reach)) {
            continue;
        }
        ++*tested;
        *dropped += Broad_TriangleApart(&box, &world[0].x, &world[1].x, &world[2].x);
        CollisionVertex *front[3] = {&vertices[0], &vertices[1], &vertices[2]};
        PolyCol_TraceMeshTriangle(context, front);
        if (both) {
            CollisionVertex *back[3] = {&vertices[2], &vertices[1], &vertices[0]};
            PolyCol_TraceMeshTriangle(context, back);
        }
    }
}

static void check_sweeps(void) {
    int hits = 0, wet = 0, tested = 0, dropped = 0;
    for (int i = 0; i < SWEEPS; ++i) {
        ActorMotion culled = make_motion();
        ActorMotion plain = culled;
        make_mesh((CVector3){culled.start.x, culled.start.y, culled.start.z});
        ContextB0 context;
        memset(&context, 0, sizeof context);
        PolyCol_StartSweep(&context, &culled);
        Graphu64_ComputeViewMatrix(&context.matrix, &culled.start, &culled.end, &g_collisionTraceViewUpVector);
        Graphu64_MultiplyAffineMatrices(&context.transform, s_prop.matrix, &context.matrix);
        context.element = &s_prop;
        context.kind = chance(0.15f) ? WATER_KIND : WALL_KIND;
        ContextB0 open = context;
        open.ray = &plain;
        PolyCol_TraceMeshPart(&context, &s_model, 0);
        trace_plainly(&open, &tested, &dropped);
        Test_Check(memcmp(&culled, &plain, sizeof culled) == 0, "the broadphase leaves the motion of the exact test");
        hits += culled.collisionState != 0;
        wet += culled.collisionState == 5;
    }
    (void)fprintf(stderr, "collision_broadphase: %d of %d sweeps hit, %d in water, %d of %d triangles lie apart\n", hits, SWEEPS, wet,
                  dropped, tested);
    Test_Check(hits > SWEEPS / 10 && wet > 20, "the sweeps meet the meshes, dry and in water");
    Test_Check(dropped > tested / 16,"the box drops its share of what the clip leaves");
}

/* The helpers alone, as another engine would call them. */
static void check_box(void) {
    const float from[3] = {0.0f, 0.0f, 0.0f}, to[3] = {100.0f, 0.0f, 0.0f};
    const BroadBox box = Broad_SweptBox(from, to, (BroadBody){.radius = 10.0f, .low = 10.0f, .high = 90.0f, .slack = 1.0f});
    const float near[3][3] = {{50.0f, 0.0f, -5.0f}, {60.0f, 0.0f, 5.0f}, {55.0f, 0.0f, 9.0f}};
    const float aside[3][3] = {{50.0f, 0.0f, 40.0f}, {60.0f, 0.0f, 45.0f}, {55.0f, 0.0f, 49.0f}};
    const float around[3][3] = {{-900.0f, 0.0f, -900.0f}, {900.0f, 0.0f, -900.0f}, {0.0f, 0.0f, 900.0f}};
    const float lost[3][3] = {{50.0f, 0.0f, 40.0f}, {NAN, NAN, NAN}, {55.0f, 0.0f, 49.0f}};
    Test_Check(box.low[0] < -24.0f && box.high[0] > 124.0f && box.low[1] < -14.0f && box.high[1] > 114.0f,
               "the box holds the reach of the body");
    Test_Check(box.high[2] < 30.0f, "the box is no wider than the body needs");
    Test_Check(!Broad_TriangleApart(&box, near[0], near[1], near[2]), "a triangle under the body stays");
    Test_Check(Broad_TriangleApart(&box, aside[0], aside[1], aside[2]), "a triangle beside the body goes");
    Test_Check(!Broad_TriangleApart(&box, around[0], around[1], around[2]), "a triangle around the body stays");
    Test_Check(!Broad_TriangleApart(&box, lost[0], lost[1], lost[2]), "a corner that is no number drops nothing");
    const float edge[3] = {1000.0f, 0.0f, 0.0f}, next[3] = {-500.0f, 0.0f, 200.0f}, thin[3] = {-500.0f, 0.0f, 0.001f};
    const float cross[3] = {0.0f, -200000.0f, 0.0f}, thinCross[3] = {0.0f, -1.0f, 0.0f}, none[3] = {0.0f, 0.0f, 0.0f};
    Test_Check(Broad_NormalHolds(edge, next, cross), "a broad triangle has a true normal");
    Test_Check(!Broad_NormalHolds(edge, thin, thinCross), "a sliver goes to the exact test");
    Test_Check(!Broad_NormalHolds(edge, none, none), "a triangle with no area goes to the exact test");
}

int main(void) {
    check_box();
    check_sweeps();
    return 0;
}
