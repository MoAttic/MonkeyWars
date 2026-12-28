/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Sweeps of the collision tests over segments, boxes, spheres, cylinders, polygons and platforms.
 */
#include "ANIM/RAY180.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "digest.h"

extern float g_frameElapsedTime;

extern s32 CCollision_TestSegmentPolygon(ActorMotion *ray, SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestSegmentDisk(ActorMotion *ray, SurfaceHit *poly, CVector3 *point,
                                      f32 radius, s32 keep);
extern s32 CCollision_TestOffsetPolygon(ActorMotion *ray, CVector3 *offset, f32 radius,
                                        SurfaceHit *poly, s32 keep);
extern s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top,
                                      f32 bottom, s32 clip, SurfaceHit *poly, s32 keep);
extern s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out);
extern s32 CCollision_IntersectSegmentRectangle(ActorMotion *ray, CQuatern *rect, f32 *t);
extern void CCollision_ProjectSegmentOntoSurface(ActorMotion *segment, SurfaceHit *query);
extern s32 CCollision_TraceActorMotion(ActorMotion *object);
extern s32 CCollision_ApplyMotionResponse(ActorMotion *a);
extern void CCollision_IntegrateGravityAndDrag(ActorMotion *motion, f32 frameStep);
extern f32 CCollision_GetSurfaceHeight(SurfaceHit *query, f32 x, f32 z);
extern s32 Plane_TestPointNearPolygon(SurfaceHit *polygon, CVector3 *point, f32 radius);
extern f32 CPlane_GetSlopeAngle(SurfaceHit *p, f32 x0, f32 z0, f32 x1, f32 z1);
extern void Plane_BuildBoxFace0(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace1(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace2(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace3(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace4(SurfaceHit *quad, CVector3 *points);
extern void Plane_BuildBoxFace5(SurfaceHit *quad, CVector3 *points);
extern void CPlatformCollision_TraceShape(ActorMotion *actor, LevelActor *owner);

enum { STEPS = 6 };

/* The collision response the motions of this test move with. No world flag is set, so no level is
 * needed. */
static CCollisionInfo2_t response;
static ActorMotion motion;
static SurfaceHit surface;

static void start_motion(CVector3 from, CVector3 to) {
    memset(&motion, 0, sizeof motion);
    memset(&surface, 0, sizeof surface);
    motion.motionSettings = &response;
    motion.start = from;
    motion.end = to;
    motion.velocity = (CVector3){to.x - from.x, to.y - from.y, to.z - from.z};
    motion.distance =
        sqrtf(motion.velocity.x * motion.velocity.x + motion.velocity.y * motion.velocity.y +
              motion.velocity.z * motion.velocity.z);
    motion.blend = 1.0f;
    surface.kind = 2;
    surface.type = 1;
}

static void digest_contact(Digest *digest, s32 hit) {
    digest_int(digest, hit);
    digest_int(digest, motion.collisionState);
    digest_float(digest, motion.blend);
    digest_floats(digest, &motion.interpolated, 3);
    digest_floats(digest, &motion.normal, 3);
}

/* The eight corners of a box in the order the face builders read them. */
static void box_corners(CVector3 *corners, float width, float height, float depth) {
    for (int i = 0; i < 8; i++) {
        const int side = i % 4;

        corners[i].x = (side == 1 || side == 2) ? width : 0.0f;
        corners[i].y = (i < 4) ? height : 0.0f;
        corners[i].z = (side < 2) ? depth : 0.0f;
    }
}

/* One diagonal sweep per cell of a grid that runs past the edges of the world. */
static void sweep(const Case *at, int i, int j, CVector3 *from, CVector3 *to) {
    const float x = at->width * ((float)i - 1.0f) / (float)(STEPS - 2);
    const float z = at->depth * ((float)j - 1.0f) / (float)(STEPS - 2);

    *from = (CVector3){x, at->width * 0.75f + 2.0f, z};
    *to = (CVector3){at->width * 0.5f - x * 0.25f, -at->width * 0.25f - 1.0f,
                     at->depth * 0.5f - z * 0.125f};
}

static void box_scenario(Digest *digest, const Case *at) {
    static void (*const faces[])(SurfaceHit *, CVector3 *) = {
        Plane_BuildBoxFace0, Plane_BuildBoxFace1, Plane_BuildBoxFace2,
        Plane_BuildBoxFace3, Plane_BuildBoxFace4, Plane_BuildBoxFace5};
    CVector3 corners[8];
    Box box = {{0.0f, 0.0f, 0.0f}, {at->width, at->width * 0.5f, at->depth}};
    CQuatern rect = {0.0f, 0.0f, at->width, at->depth};

    g_frameElapsedTime = frame_step(at);
    box_corners(corners, at->width, at->width * 0.5f, at->depth);
    for (int i = 0; i < STEPS; i++) {
        for (int j = 0; j < STEPS; j++) {
            CVector3 from;
            CVector3 to;
            f32 t = -1.0f;

            sweep(at, i, j, &from, &to);
            start_motion(from, to);
            digest_int(digest, CCollision_IntersectSegmentBox(&motion, &box, &t));
            digest_float(digest, t);
            digest_int(digest, CCollision_IntersectSegmentRectangle(&motion, &rect, &t));
            digest_float(digest, t);
            for (int face = 0; face < 6; face++) {
                start_motion(from, to);
                faces[face](&surface, corners);
                digest_floats(digest, &surface.normal, 3);
                digest_contact(digest, CCollision_TestSegmentPolygon(&motion, &surface, 1));
            }
        }
    }
}

static void round_scenario(Digest *digest, const Case *at) {
    CVector3 center = {at->width * 0.5f, 0.0f, at->depth * 0.5f};
    const float radius = at->width * 0.3f + 0.25f;

    for (int i = 0; i < STEPS; i++) {
        for (int j = 0; j < STEPS; j++) {
            CVector3 from;
            CVector3 to;

            sweep(at, i, j, &from, &to);
            start_motion(from, to);
            surface.type = 3;
            digest_contact(digest,
                           CCollision_TestRayCylinder(&motion, &center, radius, at->width,
                                                      -at->width, (i + j) % 2, &surface, 1));
            start_motion(from, to);
            surface.normal = (CVector3){0.0f, 1.0f, 0.0f};
            surface.vertexCount = 4;
            digest_contact(digest,
                           CCollision_TestSegmentDisk(&motion, &surface, &center, radius, 1));
            start_motion(from, to);
            surface.normal = (CVector3){0.0f, 1.0f, 0.0f};
            surface.vertexCount = 1;
            digest_contact(digest,
                           CCollision_TestOffsetPolygon(&motion, &center, radius, &surface, 1));
        }
    }
}

static void polygon_scenario(Digest *digest, const Case *at) {
    CVector3 corners[8];

    box_corners(corners, at->width, at->width * 0.25f, at->depth);
    memset(&surface, 0, sizeof surface);
    Plane_BuildBoxFace0(&surface, corners);
    /* Tilts the floor, so heights and slopes depend on the point. */
    surface.normal = (CVector3){0.28f, 0.96f, 0.0f};
    for (int i = 0; i < STEPS; i++) {
        for (int j = 0; j < STEPS; j++) {
            CVector3 point = {at->width * ((float)i - 1.0f) / 4.0f, 0.5f,
                              at->depth * ((float)j - 1.0f) / 4.0f};
            SurfaceHit floor = surface;

            digest_float(digest, CCollision_GetSurfaceHeight(&floor, point.x, point.z));
            digest_float(digest, CPlane_GetSlopeAngle(&floor, 0.0f, 0.0f, point.x, point.z));
            for (int type = 1; type <= 3; type += 2) {
                floor.type = type;
                digest_int(digest, Plane_TestPointNearPolygon(&floor, &point, at->width * 0.1f));
            }
        }
    }
}

static void response_scenario(Digest *digest, const Case *at) {
    static const s32 modes[] = {1, 2, 3, 4, 5, 6, 7, 8};

    g_frameElapsedTime = frame_step(at);
    response = (CCollisionInfo2_t){.GravityAcceleration = -1.5f,
                                   .BounceReturnEnergy = 0.5f,
                                   .GroundFriction = 0.2f,
                                   .AirFriction = 0.05f};
    for (int i = 0; i < 8; i++) {
        const CVector3 from = {at->width * 0.5f, at->width * 0.25f, at->depth * 0.5f};
        const CVector3 to = {at->width * 0.75f, 0.0f, at->depth * 0.25f};

        start_motion(from, to);
        motion.orientation = (CVector3){at->width * 0.01f, -2.0f, at->depth * 0.01f};
        motion.orientationActive = 1;
        motion.candidateIndex = 1;
        motion.horizontalTicks = 3;
        motion.verticalTicks = 2;
        for (int tick = 0; tick < 8; tick++) {
            CCollision_IntegrateGravityAndDrag(&motion, g_frameElapsedTime);
            CCollision_ProjectSegmentOntoSurface(&motion,
                                                 &(SurfaceHit){.normal = {0.0f, 1.0f, 0.0f}});
            motion.collisionState = 1 + (tick + i) % 4;
            motion.mode = modes[i];
            motion.normal = (CVector3){0.6f, 0.8f, 0.0f};
            motion.blend = 0.5f;
            motion.interpolated = motion.start;
            motion.damping = 0.125f;
            digest_int(digest, CCollision_ApplyMotionResponse(&motion));
            digest_int(digest, motion.mode);
            digest_floats(digest, &motion.position, 3);
            digest_floats(digest, &motion.projectedOrientation, 3);
            digest_floats(digest, &motion.velocity, 3);
            digest_floats(digest, &motion.end, 3);
        }
        digest_int(digest, CCollision_TraceActorMotion(&motion));
        digest_float(digest, motion.distance);
        digest_floats(digest, &motion.direction, 3);
        digest_floats(digest, &motion.boundsMin, 6);
        digest_floats(digest, motion.horizontalBounds, 4);
    }
}

/* The shape of a platform sits 0x14 bytes into its definition record. */
typedef struct {
    u8 header[0x14];
    CollisionShapeDefinition shape;
} PlatformDefinition;

static void platform_scenario(Digest *digest, const Case *at) {
    static LevelActor platform;
    static PlatformDefinition definition;

    response = (CCollisionInfo2_t){.InstanceBehavior = 1};
    for (int kind = 1; kind <= 2; kind++) {
        memset(&definition, 0, sizeof definition);
        definition.shape.kind = (u16)kind;
        definition.shape.radius = at->width * 0.25f + 0.5f;
        definition.shape.halfWidth = at->width * 0.5f + 1.0f;
        definition.shape.halfDepth = at->depth * 0.5f + 1.0f;
        definition.shape.height = at->width * 0.25f + 1.0f;
        memset(&platform, 0, sizeof platform);
        platform.definition = &definition;
        platform.position0 = (CVector3){at->width * 0.5f, 0.0f, at->depth * 0.5f};
        platform.rotation = (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
        platform.yaw = 0.37f;
        for (int i = 0; i < STEPS; i++) {
            for (int j = 0; j < STEPS; j++) {
                CVector3 from;
                CVector3 to;

                sweep(at, i, j, &from, &to);
                if ((i + j) % 2 != 0) {
                    const CVector3 swap = from;

                    from = to;
                    to = swap;
                }
                start_motion(from, to);
                CPlatformCollision_TraceShape(&motion, &platform);
                digest_contact(digest, motion.collisionState);
            }
        }
    }
}

int main(void) {
    check_scenario("box", box_scenario, 4);
    check_scenario("round", round_scenario, 4);
    check_scenario("polygon", polygon_scenario, 4);
    check_scenario("response", response_scenario, 16);
    check_scenario("platform", platform_scenario, 4);
    return 0;
}
