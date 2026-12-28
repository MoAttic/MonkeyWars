/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Collision and physics give the same bits from fresh memory filled with 0xA5 and with 0x5A, at odd
 * world scales and tick rates, and different bits for different scales and rates. The behaviour
 * itself is checked at 640x480 and 60 Hz. */
#include "world.h"

#include "ANIM/CPLANE_RESETCONTACT.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

extern s32 CCollision_TestSegmentPolygon(ActorMotion *ray, SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestSegmentDisk(ActorMotion *ray, SurfaceHit *poly, CVector3 *point,
                                      f32 radius, s32 keep);
extern s32 CCollision_TestOffsetPolygon(ActorMotion *ray, CVector3 *offset, f32 radius,
                                        SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top,
                                      f32 bottom, s32 clip, SurfaceHit *poly, s32 keep);
extern s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out);
extern s32 CCollision_IntersectSegmentRectangle(ActorMotion *ray, CQuatern *rect, f32 *out);
extern void Plane_BuildBoxFace0(SurfaceHit *quad, CVector3 *points);
extern void CPlane_BuildTriangleNormal(SurfaceHit *triangle);
extern f32 CPlane_GetSlopeAngle(SurfaceHit *polygon, f32 x0, f32 z0, f32 x1, f32 z1);
extern s32 CCollision_SweepPoint(LevelActor *actor, CVector3 start, CVector3 end,
                                 CCollisionInfo2_t *settings);
extern s32 CCollision_SweepUniformExtent(LevelActor *actor, CVector3 start, CVector3 end,
                                         CCollisionInfo2_t *settings, f32 extent);
extern s32 Unicol_SweepActorMotion(LevelActor *actor, CVector3 start, CVector3 end,
                                   CCollisionInfo2_t *settings, f32 reach, f32 radius, f32 height,
                                   f32 baseOffset);
extern s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 position, u32 *settings, f32 frameStep);
extern void CPolyCollision_TraceCeilingTriangle(ActorMotion *motion);
extern void CPlatformCollision_ProcessRiderMotion(ActorMotion *motion, LevelActor *rider);
extern void *Scene_ResolveFloorPolygon(void *polygon, CVector3 *position);
extern f32 Region_GetPolygonHeight(void *polygon, f32 x, f32 z);
extern f32 Graphu64_GetTrianglePlaneHeight(void *polygon, f32 x, f32 z);
extern CCollisionInfo2_t g_playerCollisionProbe;

/* The behaviour checks hold for the reference world only. The matrix runs record bits. */
static bool reference(const Run *run) {
    return run->sx == 1.0f && run->sz == 1.0f && run->hz == 60;
}

static void expect(const Run *run, bool holds, const char *message) {
    if (reference(run)) {
        Test_Check(holds, message);
    }
}

static bool near(float value, float expected, float tolerance) {
    return fabsf(value - expected) <= tolerance;
}

static CVector3 at(const Run *run, float x, float y, float z) {
    return (CVector3){x * run->sx, y, z * run->sz};
}

/* A motion from start to end with nothing met yet, over poison. */
static void start_motion(const Run *run, ActorMotion *motion, CVector3 start, CVector3 end) {
    memset(motion, run->poison, sizeof *motion);
    motion->actorFlags = 0;
    motion->start = start;
    motion->end = end;
    motion->velocity = (CVector3){end.x - start.x, end.y - start.y, end.z - start.z};
    motion->distance =
        sqrtf(motion->velocity.x * motion->velocity.x + motion->velocity.y * motion->velocity.y +
              motion->velocity.z * motion->velocity.z);
    CPlane_ResetContact(motion);
}

/* A quad that faces -x at the given x. */
static void start_wall(const Run *run, SurfaceHit *wall, float x, float half) {
    memset(wall, run->poison, sizeof *wall);
    wall->type = 3;
    wall->response = 0.0f;
    wall->kind = 2;
    wall->category = 0;
    wall->flags = 0;
    wall->input = NULL;
    wall->index = -1;
    wall->vertexCount = 4;
    wall->vertices[0] = at(run, x, -half, -half);
    wall->vertices[1] = at(run, x, half, -half);
    wall->vertices[2] = at(run, x, half, half);
    wall->vertices[3] = at(run, x, -half, half);
    CPlane_BuildTriangleNormal(wall);
    if (wall->normal.x > 0.0f) {
        const CVector3 swapped = wall->vertices[1];
        wall->vertices[1] = wall->vertices[3];
        wall->vertices[3] = swapped;
        CPlane_BuildTriangleNormal(wall);
    }
}

static void digest_contact(Run *run, const ActorMotion *motion, s32 hit) {
    Digest_Int(run, hit);
    Digest_Int(run, motion->collisionState);
    Digest_Float(run, motion->blend);
    if (motion->collisionState != 0) {
        Digest_Vector(run, motion->interpolated);
        Digest_Vector(run, motion->normal);
    }
}

/* The displacement of one tick of a body at the given speed in units per second. */
static float step(const Run *run, float speed) {
    return speed / (float)run->hz;
}

static void primitives(Run *run) {
    ActorMotion motion;
    SurfaceHit wall;
    SurfaceHit farWall;
    const CVector3 origin = at(run, 0, 0, 0);
    const float reach = step(run, 6000.0f);

    World_Reset(run);
    start_wall(run, &wall, 40.0f, 200.0f);
    start_motion(run, &motion, origin, at(run, reach, 3.0f, 7.0f));
    s32 hit = CCollision_TestSegmentPolygon(&motion, &wall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 1 && near(motion.interpolated.x, 40.0f, 0.001f),
           "a segment stops at the wall ahead");

    /* Past the edge of the quad, away from it, along it and not moving. */
    start_motion(run, &motion, at(run, 0, 0, 300), at(run, reach, 0, 300));
    hit = CCollision_TestSegmentPolygon(&motion, &wall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 0, "a segment beside the quad misses");
    start_motion(run, &motion, origin, at(run, -reach, 0, 0));
    hit = CCollision_TestSegmentPolygon(&motion, &wall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 0, "a segment that leaves the face misses");
    start_motion(run, &motion, at(run, 40, 0, 0), at(run, 40, 50, 0));
    hit = CCollision_TestSegmentPolygon(&motion, &wall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 0, "a coplanar segment misses");
    start_motion(run, &motion, origin, origin);
    hit = CCollision_TestSegmentPolygon(&motion, &wall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 0, "a segment of no length misses");

    /* Grazing the edge counts as inside. */
    start_motion(run, &motion, at(run, 0, 0, 200), at(run, reach, 0, 200));
    hit = CCollision_TestSegmentPolygon(&motion, &wall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 1, "a segment along the edge of the quad hits");

    /* The nearest of two walls wins in either order. */
    start_wall(run, &farWall, 70.0f, 200.0f);
    for (int order = 0; order < 2; ++order) {
        start_motion(run, &motion, origin, at(run, reach, 0, 0));
        hit = CCollision_TestSegmentPolygon(&motion, order == 0 ? &wall : &farWall, 1);
        hit += CCollision_TestSegmentPolygon(&motion, order == 0 ? &farWall : &wall, 1);
        digest_contact(run, &motion, hit);
        expect(run, near(motion.interpolated.x, 40.0f, 0.001f), "the nearest wall is kept");
        expect(run, hit == (order == 0 ? 1 : 2), "a farther wall does not replace a nearer one");
    }

    CVector3 center = at(run, 50, 0, 0);
    wall.type = 3;
    for (int offset = 0; offset < 3; ++offset) {
        static const float side[3] = {0.0f, 10.0f, 9.0f};
        start_motion(run, &motion, at(run, 0, 0, side[offset]), at(run, reach, 0, side[offset]));
        start_wall(run, &farWall, 0.0f, 1.0f);
        hit = CCollision_TestRayCylinder(&motion, &center, 10.0f * run->sz, 5.0f, -5.0f, 1,
                                         &farWall, 1);
        digest_contact(run, &motion, hit);
        expect(run, hit == (offset != 1),
               "a ray tangent to a cylinder misses and one inside it hits");
    }
    start_motion(run, &motion, origin, at(run, 0, reach, 0));
    hit = CCollision_TestRayCylinder(&motion, &center, 10.0f, 5.0f, -5.0f, 1, &farWall, 1);
    digest_contact(run, &motion, hit);
    expect(run, hit == 0, "a vertical ray has no cylinder side to hit");

    Box box = {.min = at(run, 30, -10, -10), .max = at(run, 60, 10, 10)};
    f32 t = 0.0f;
    start_motion(run, &motion, origin, at(run, reach, 1.0f, 1.0f));
    hit = CCollision_IntersectSegmentBox(&motion, &box, &t);
    Digest_Int(run, hit);
    Digest_Float(run, hit ? t : -1.0f);
    expect(run, hit == 1 && near(t, 0.3f, 0.001f), "a segment enters the box");
    start_motion(run, &motion, at(run, 40, 0, 0), at(run, 40, 0, 0));
    hit = CCollision_IntersectSegmentBox(&motion, &box, &t);
    Digest_Int(run, hit);
    expect(run, hit == 1 && t == 0.0f, "a point inside the box hits at once");
    start_motion(run, &motion, origin, origin);
    hit = CCollision_IntersectSegmentBox(&motion, &box, &t);
    Digest_Int(run, hit);
    expect(run, hit == 0, "a point outside the box misses");

    CQuatern rect = {30.0f * run->sx, -10.0f * run->sz, 60.0f * run->sx, 10.0f * run->sz};
    start_motion(run, &motion, origin, at(run, reach, 0, 2.0f));
    hit = CCollision_IntersectSegmentRectangle(&motion, &rect, &t);
    Digest_Int(run, hit);
    Digest_Float(run, hit ? t : -1.0f);
    expect(run, hit == 1 && near(t, 0.3f, 0.001f), "a segment enters the sector rectangle");

    /* A disk on a face that looks up, and the offset polygon of a swept sphere. */
    CVector3 corners[4] = {at(run, -50, 0, 50), at(run, 50, 0, 50), at(run, 50, 0, -50),
                           at(run, -50, 0, -50)};
    CVector3 axis = at(run, 0, 0, 0);
    for (int i = 0; i < 2; ++i) {
        start_wall(run, &farWall, 0.0f, 1.0f);
        Plane_BuildBoxFace0(&farWall, corners);
        const float x = i == 0 ? 3.0f : 30.0f;
        start_motion(run, &motion, at(run, x, step(run, 900.0f), 0),
                     at(run, x, -step(run, 900.0f), 0));
        hit = CCollision_TestSegmentDisk(&motion, &farWall, &axis, 10.0f * run->sx, 1);
        digest_contact(run, &motion, hit);
        expect(run, hit == (i == 0), "a disk holds the points within its radius");
    }
    for (int i = 0; i < 2; ++i) {
        start_wall(run, &wall, 40.0f, 200.0f);
        const float z = i == 0 ? 205.0f : 230.0f;
        start_motion(run, &motion, at(run, 0, 0, z), at(run, reach, 0, z));
        hit = CCollision_TestOffsetPolygon(&motion, NULL, 10.0f * run->sz, &wall, 1);
        digest_contact(run, &motion, hit);
        expect(run, hit == (i == 0), "a swept sphere meets an edge within its radius only");
    }

    /* The slope of a ramp seen along and across it. */
    start_wall(run, &wall, 40.0f, 200.0f);
    wall.normal = (CVector3){-0.6f, 0.8f, 0.0f};
    Digest_Float(run, CPlane_GetSlopeAngle(&wall, 0, 0, reach, 0));
    Digest_Float(run, CPlane_GetSlopeAngle(&wall, 0, 0, 0, reach));
    Digest_Float(run, CPlane_GetSlopeAngle(&wall, 5, 5, 5, 5));
}

static void digest_result(Run *run, s32 count) {
    const CollisionResult *result = g_collisionCurrentActor;

    Digest_Int(run, count);
    if (count != 0) {
        Digest_Int(run, result->kind);
        Digest_Vector(run, result->point);
        Digest_Vector(run, result->normal);
    }
}

static void world(Run *run) {
    World_Reset(run);
    /* Two walls in different sectors, the farther one gathered first. */
    World_AddWall(run, 0, 200.0f, -100.0f, 300.0f);
    World_AddWall(run, 1, 120.0f, -100.0f, 300.0f);
    World_AddFloor(run, 0, -600.0f, 600.0f, 0.0f);

    const float reach = step(run, 18000.0f);
    const CVector3 start = at(run, 0, 50, 0);
    s32 count = CCollision_SweepPoint(NULL, start, at(run, reach, 50, 11), &g_playerCollisionProbe);
    digest_result(run, count);
    expect(run, count == 1 && near(g_collisionCurrentActor->point.x, 120.0f, 0.5f),
           "a sweep stops at the nearest wall of any sector");

    static const float extents[3] = {4.0f, 17.0f, 39.0f};
    for (int i = 0; i < 3; ++i) {
        count = CCollision_SweepUniformExtent(NULL, start, at(run, reach, 50, 0),
                                              &g_playerCollisionProbe, extents[i]);
        digest_result(run, count);
        expect(run, count == 1 && near(g_collisionCurrentActor->point.x, 120.0f - extents[i], 0.5f),
               "a swept sphere stops one radius short of the wall");
        count = Unicol_SweepActorMotion(NULL, at(run, 0, 1, 0), at(run, reach, 1, 0),
                                        &g_playerCollisionProbe, extents[i], extents[i] + 5.0f,
                                        extents[i] * 4.0f, extents[i] * 3.0f);
        digest_result(run, count);
    }
    count = CCollision_SweepPoint(NULL, start, at(run, 0, -reach, 0), &g_playerCollisionProbe);
    digest_result(run, count);
    expect(run, count == 1 && near(g_collisionCurrentActor->point.y, 0.0f, 0.5f),
           "a drop lands on the floor");
    count = CCollision_SweepPoint(NULL, start, start, &g_playerCollisionProbe);
    digest_result(run, count);
    expect(run, count == 0, "a sweep of no length meets nothing");
    count = CCollision_SweepPoint(NULL, start, at(run, -reach, 50, 0), &g_playerCollisionProbe);
    digest_result(run, count);
    expect(run, count == 0, "a sweep into open space meets nothing");

    /* Floor regions: two stacked floors and a volume with a ceiling. */
    void *low = World_AddRegion(run, 0, 0, 100, 0.0f, 0.0f, 0, 0);
    void *high = World_AddRegion(run, 0, 0, 100, 200.0f, 200.0f, 0, 0);
    void *volume = World_AddRegion(run, 300, 0, 100, -40.0f, 60.0f, 1, 0x400000);
    static const float probes[6][3] = {{10, 5, 10},  {10, 190, 10}, {10, 101, 10},
                                       {310, 0, 10}, {90, 0, 90},   {700, 0, 10}};
    for (int i = 0; i < 6; ++i) {
        CVector3 position = at(run, probes[i][0], probes[i][1], probes[i][2]);
        void *found = Scene_ResolveFloorPolygon(NULL, &position);
        void *again = Scene_ResolveFloorPolygon(found, &position);
        const int which = found == low ? 1 : found == high ? 2 : found == volume ? 3 : 0;
        Digest_Int(run, which);
        Digest_Int(run, again == found);
        if (found != NULL) {
            Digest_Float(run, Region_GetPolygonHeight(found, position.x, position.z));
            Digest_Float(run, Graphu64_GetTrianglePlaneHeight(found, position.x, position.z));
        }
        static const int wanted[6] = {1, 2, 2, 3, 0, 0};
        expect(run, which == wanted[i], "the region lookup picks the floor of the point");
    }

    /* The top of a region volume stops a fall into it at its height, moved by the margin of the
     * body. */
    ActorMotion motion;
    CCollisionInfo2_t settings = g_playerCollisionProbe;
    settings.dwFlags = 0x80008;
    for (int margin = 0; margin < 2; ++margin) {
        start_motion(run, &motion, at(run, 310, 60.0f + step(run, 3000.0f), 10),
                     at(run, 310, 60.0f - step(run, 3000.0f), 10));
        motion.motionSettings = &settings;
        motion.floorPolygon = volume;
        motion.heightMargin = margin == 0 ? 0.0f : -0.45f;
        CPolyCollision_TraceCeilingTriangle(&motion);
        digest_contact(run, &motion, motion.collisionState);
        expect(run,
               motion.collisionState == 5 &&
                   near(motion.interpolated.y, 60.0f + motion.heightMargin, 0.01f),
               "a fall meets the top of the region volume");
        if (motion.collisionState != 0) {
            Digest_Int(run, motion.contactAuxValue);
        }
    }
}

static void digest_rider(Run *run, const ActorMotion *motion, const LevelActor *rider,
                         const Platform *platform) {
    Digest_Int(run, (int32_t)motion->flags);
    Digest_Int(run, rider->motionState);
    Digest_Int(run, rider->attached == (const void *)&platform->actor);
    Digest_Vector(run, rider->position0);
    Digest_Vector(run, rider->position1);
}

/* The motion a platform makes this tick, as its own move hands it to the instance collision. */
static void start_platform_motion(const Run *run, ActorMotion *motion, Platform *platform,
                                  CVector3 delta) {
    const CVector3 from = platform->actor.position0;

    start_motion(run, motion, from,
                 (CVector3){from.x + delta.x, from.y + delta.y, from.z + delta.z});
    motion->actor = &platform->actor;
    motion->motionSettings = &g_collisionProfiles[COLLISION_PROFILE_GROUND];
    motion->flags = 0;
    motion->radius = 0.0f;
}

static void platforms(Run *run) {
    ActorMotion motion;
    LevelActor rider;

    for (int kind = 1; kind <= 2; ++kind) {
        /* A rising platform carries its rider. Its top is 20 units above its position. */
        World_Reset(run);
        Platform *lift = World_AddPlatform(run, kind, 0, 0, 0);
        World_InitBody(run, &rider, 5, 20, 5);
        const float rise = step(run, 48.0f);
        for (int tick = 0; tick < 24; ++tick) {
            rider.position0.y = lift->actor.position0.y + 20.0f;
            rider.motionState = 0;
            start_platform_motion(run, &motion, lift, (CVector3){0.0f, rise, 0.0f});
            const float top = rider.position0.y;
            World_ScrubStack(run->poison);
            CPlatformCollision_ProcessRiderMotion(&motion, &rider);
            digest_rider(run, &motion, &rider, lift);
            expect(run,
                   rider.attached == (void *)&lift->actor &&
                       ((uint32_t)rider.motionState & 3U) == 2U &&
                       near(rider.position0.y, top + 0.4096f, 0.01f),
                   "a rising platform lifts the body on it");
            lift->actor.position0.y += rise;
        }

        /* The same under a low ceiling: the lift is blocked. */
        World_Reset(run);
        lift = World_AddPlatform(run, kind, 0, 0, 0);
        World_AddCeiling(run, 0, -200.0f, 200.0f, 20.0f + g_body.height + 0.2f);
        World_InitBody(run, &rider, 5, 20, 5);
        start_platform_motion(run, &motion, lift, (CVector3){0.0f, rise, 0.0f});
        CPlatformCollision_ProcessRiderMotion(&motion, &rider);
        digest_rider(run, &motion, &rider, lift);
        expect(run,
               (motion.flags & 8U) != 0 && ((uint32_t)rider.motionState & 0x10U) != 0U &&
                   rider.position0.y == 20.0f,
               "a ceiling blocks the lift");

        /* A platform that moves sideways, with a body ahead of it and one behind it. */
        for (int side = 0; side < 2; ++side) {
            World_Reset(run);
            Platform *pusher = World_AddPlatform(run, kind, 0, 0, 0);
            World_InitBody(run, &rider, side == 0 ? 90.0f : -90.0f, 5, 3);
            const float push = step(run, 3000.0f) * run->sx;
            start_platform_motion(run, &motion, pusher, (CVector3){push, 0.0f, 0.0f});
            CPlatformCollision_ProcessRiderMotion(&motion, &rider);
            digest_rider(run, &motion, &rider, pusher);
            /* A cylinder side is left to the digest: it aims by the platform's velocity. */
            if (kind == 2 && side == 0) {
                expect(run, (motion.flags & 8U) != 0 && near(rider.position1.x, push, 0.001f),
                       "a side of a box platform pushes");
            }
        }

        /* A platform that comes down on a body is blocked by it. */
        World_Reset(run);
        Platform *press = World_AddPlatform(run, kind, 0, 110, 0);
        World_InitBody(run, &rider, 5, 8, 5);
        start_platform_motion(run, &motion, press, (CVector3){0.0f, -step(run, 600.0f), 0.0f});
        CPlatformCollision_ProcessRiderMotion(&motion, &rider);
        digest_rider(run, &motion, &rider, press);
        expect(run, (motion.flags & 8U) != 0 && ((uint32_t)rider.motionState & 0x10U) != 0U,
               "a body blocks a falling platform");

        /* A falling body lands on a platform through its own movement and rides it. */
        World_Reset(run);
        Platform *floor = World_AddPlatform(run, kind, 0, 0, 0);
        World_InitBody(run, &rider, 5, 60, 5);
        u32 *ground = (u32 *)&g_collisionProfiles[COLLISION_PROFILE_GROUND];
        for (int tick = 0; tick < 48; ++tick) {
            World_ScrubStack(run->poison);
            Digest_Int(run, Unicol_MoveActorWithCollision(&rider, rider.position0, ground, g_frameElapsedTime));
            digest_rider(run, &motion, &rider, floor);
        }
        expect(run, near(rider.position0.y, 20.0f, 1.5f), "a fall ends on the top of a platform");
    }
}

/* Moves the body for a number of ticks with a horizontal velocity, which the game resets every
 * tick. */
static void walk(Run *run, LevelActor *body, float vx, float vz, int ticks) {
    u32 *ground = (u32 *)&g_collisionProfiles[COLLISION_PROFILE_GROUND];

    for (int tick = 0; tick < ticks; ++tick) {
        body->position1.x = vx;
        body->position1.z = vz;
        World_ScrubStack(run->poison);
        const s32 contacts = Unicol_MoveActorWithCollision(body, body->position0, ground, g_frameElapsedTime);
        Digest_Int(run, contacts);
        Digest_Int(run, body->motionState);
        Digest_Vector(run, body->position0);
        Digest_Vector(run, body->position1);
        Digest_Float(run, body->floorHeight);
        Digest_Vector(run, body->floorDirection);
    }
}

static void movement(Run *run) {
    LevelActor body;
    static const BodySize bodies[3] = {
        {12.0f, 15.0f, 60.0f}, {20.0f, 25.0f, 100.0f}, {35.0f, 40.0f, 180.0f}};

    for (int i = 0; i < 3; ++i) {
        /* A step up, then a wall too tall to climb. */
        World_Reset(run);
        g_body = bodies[i];
        World_AddFloor(run, 0, -600.0f, 100.0f, 0.0f);
        World_AddWall(run, 0, 100.0f, 0.0f, 20.0f);
        World_AddFloor(run, 1, 100.0f, 600.0f, 20.0f);
        World_AddWall(run, 1, 300.0f, 20.0f, 500.0f);
        World_InitBody(run, &body, 0, 2, 0);
        walk(run, &body, 300.0f, 0.0f, 90);
        expect(run, near(body.position0.y, 20.0f, 2.0f) && body.position0.x > 110.0f,
               "a low step is climbed");
        expect(run, body.position0.x < 300.0f, "a tall wall stops the body");
        /* Sliding along the wall keeps the motion beside it. */
        const float before = body.position0.z;
        walk(run, &body, 200.0f, 200.0f, 30);
        expect(run, body.position0.x < 300.0f && body.position0.z > before + 30.0f,
               "a body slides along a wall");

        /* A walkable ramp, then a steep face. */
        World_Reset(run);
        g_body = bodies[i];
        World_AddFloor(run, 0, -600.0f, 60.0f, 0.0f);
        const float ramp[4][3] = {{60, 0, -600}, {260, 80, -600}, {260, 80, 600}, {60, 0, 600}};
        const float steep[4][3] = {
            {260, 80, -600}, {320, 500, -600}, {320, 500, 600}, {260, 80, 600}};
        World_AddQuad(run, 1, ramp, 0);
        World_AddQuad(run, 1, steep, 0);
        World_InitBody(run, &body, 0, 2, 0);
        walk(run, &body, 250.0f, 13.0f, 12);
        expect(run, body.position0.y > 20.0f && body.position0.x < 260.0f,
               "a ramp raises the body");
        walk(run, &body, 250.0f, 13.0f, 40);

        /* A jump under a low ceiling, and a start just inside the floor. */
        World_Reset(run);
        g_body = bodies[i];
        World_AddFloor(run, 0, -600.0f, 600.0f, 0.0f);
        World_AddCeiling(run, 1, -600.0f, 600.0f, bodies[i].height + 30.0f);
        World_InitBody(run, &body, 0, 1, 0);
        body.position1.y = 900.0f;
        float highest = 0.0f;
        for (int tick = 0; tick < 45; ++tick) {
            walk(run, &body, 0.0f, 0.0f, 1);
            highest = body.position0.y > highest ? body.position0.y : highest;
        }
        expect(run, highest <= 31.0f, "the ceiling holds the head of a jumping body");
        expect(run, near(body.position0.y, 0.0f, 2.0f), "the body comes back to the floor");
        World_InitBody(run, &body, 0, -0.5f, 0);
        walk(run, &body, 0.0f, 0.0f, 6);
        expect(run, body.position0.y >= -1.0f,
               "a body just under the floor does not fall through it");
    }
}

static uint64_t run_once(void (*scenario)(Run *), uint8_t poison, float sx, float sz, int hz) {
    Run run = {
        .poison = poison, .sx = sx, .sz = sz, .hz = hz, .digest = UINT64_C(14695981039346656037)};

    scenario(&run);
    return run.digest;
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(Run *);
    } scenarios[] = {{"primitives", primitives},
                     {"world", world},
                     {"platforms", platforms},
                     {"movement", movement}};
    static const int sizes[][2] = {{640, 480}, {20000, 10984}, {1337, 777}, {419, 1999}};
    static const int rates[] = {37, 60, 144, 984};
    uint64_t seen[16];
    int count = 0;

    Test_Check(argc == 2, "one scenario is named");
    for (size_t s = 0; s < sizeof scenarios / sizeof scenarios[0]; ++s) {
        if (strcmp(argv[1], scenarios[s].name) != 0) {
            continue;
        }
        for (size_t size = 0; size < sizeof sizes / sizeof sizes[0]; ++size) {
            for (size_t rate = 0; rate < sizeof rates / sizeof rates[0]; ++rate) {
                const float sx = (float)sizes[size][0] / 640.0f;
                const float sz = (float)sizes[size][1] / 480.0f;
                const uint64_t first = run_once(scenarios[s].run, 0xA5, sx, sz, rates[rate]);
                const uint64_t second = run_once(scenarios[s].run, 0x5A, sx, sz, rates[rate]);

                Test_Check(first == second, "the two poisons give the same bits");
                for (int i = 0; i < count; ++i) {
                    Test_Check(seen[i] != first, "another scale or tick rate gives other bits");
                }
                seen[count++] = first;
            }
        }
        printf("game_collision_determinism_%s: ok\n", scenarios[s].name);
        return 0;
    }
    Test_Check(false, "the scenario is known");
    return 1;
}
