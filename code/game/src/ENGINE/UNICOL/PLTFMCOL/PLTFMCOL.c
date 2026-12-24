#include <math.h>
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "ANIM/RAY180.H"
#include "PLTFMCOL/PLTFMCOL.H"
#include "TYPES.H"
#include "COMMON/OBJ.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"

extern f32 Gobjinst_GetActorRadius(void *);
extern f32 Gobjinst_GetActorHeight(void *);
extern f32 InstHdr_GetActorBaseOffset(void *);
extern f32 InstHdr_GetActorReach(void *);
extern s32 Unicol_SweepActorMotion(void *, CVector3, CVector3, struct CCollisionInfo2_t *, f32, f32, f32, f32);

/* 80241940.CPP */
/* Builds the eight world-space corners of an object's collision box: the extents come from the shape at
 * 0x18 + 0x14 (half width and depth, or the radius for a cylinder of kind 1), grown by the optional
 * attachment's sizes from Gobjinst_GetActorRadius, Gobjinst_GetActorHeight and InstHdr_GetActorBaseOffset_Pltfmcol; the box is turned by the object's
 * rest matrix from 0x2A4 and its heading 0x6C composed with its orientation at 0x5C, moved to its position
 * and, for shapes flagged 1, its bottom corners are dropped to the ground height of the given floor. */


extern void BuildPitchMatrix(f32 *, f32);
extern void MultiplyQuaternions(CQuatern *, CQuatern *, CQuatern *);
extern void MatrixFromQuaternion(f32 *, f32 *);
extern void Graphu64_MultiplyAffineMatrices(f32 *, f32 *, f32 *);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void Graphu64_TransformPoints(f32 *, CVector3 *, CVector3 *, s32);

void CPlatformCollision_BuildWorldBounds(char *obj, CVector3 *corners, char *floor, LevelActor *attachment) {
    f32 matrix[16];
    f32 rest[16];
    f32 turn[16];
    CQuatern yaw;
    CQuatern orient;
    CollisionShapeDefinition *shape;
    char *anim;
    f32 grow;
    f32 lift;
    f32 extra;
    f32 extentX;
    f32 extentZ;
    f32 height;
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;
    f32 top;
    f32 bottom;
    f32 diff;
    f32 sine;
    f32 angle;

    anim = &((LevelActor *)obj)->behavior.flags;
    shape = (CollisionShapeDefinition *)(&((struct ActorDefinitionFlagsView *)(((LevelActor *)obj)->definition))->flags);
#line 59
    if (attachment != NULL) {
        grow = Gobjinst_GetActorRadius(attachment);
        lift = Gobjinst_GetActorHeight(attachment);
        extra = InstHdr_GetActorBaseOffset(attachment);
#line 63
    } else {
        lift = 0.0f;
        grow = 0.0f;
        extra = 0.0f;
    }
    diff = extra - lift;
    if (shape->kind != 1) {
        extentX = shape->halfWidth * 0.5f + grow * 0.5f;
        extentZ = shape->halfDepth * 0.5f + grow * 0.5f;
        height = shape->height + extra;
    } else {
        extentZ = shape->radius + grow;
        height = shape->height + extra;
        extentX = extentZ;
    }
    bottom = shape->center.y + diff;
    minX = shape->center.x - extentX;
    top = shape->center.y + height;
    maxZ = shape->center.z + extentZ;
    maxX = shape->center.x + extentX;
    minZ = shape->center.z - extentZ;
    corners[0].x = minX;
    corners[0].y = top;
    corners[0].z = maxZ;
    corners[1].x = maxX;
    corners[1].y = top;
    corners[1].z = maxZ;
    corners[2].x = maxX;
    corners[2].y = top;
    corners[2].z = minZ;
    corners[3].x = minX;
    corners[3].y = top;
    corners[3].z = minZ;
    corners[4].x = minX;
    corners[4].y = bottom;
    corners[4].z = maxZ;
    corners[5].x = maxX;
    corners[5].y = bottom;
    corners[5].z = maxZ;
    corners[6].x = maxX;
    corners[6].y = bottom;
    corners[6].z = minZ;
    corners[7].x = minX;
    corners[7].y = bottom;
    corners[7].z = minZ;
    BuildPitchMatrix(rest, ((Dest *)anim)->restPitch);
    sine = sinf(((LevelActor *)obj)->yaw * 0.5f);
    yaw.x = 0.0f;
    yaw.y = sine;
    yaw.z = 0.0f;
    angle = ((LevelActor *)obj)->yaw * 0.5f;
    g_turretAimSine = sine;
    yaw.w = cosf(angle);
    MultiplyQuaternions(&orient, &yaw, &((LevelActor *)obj)->rotation);
    MatrixFromQuaternion(&orient, turn);
    Graphu64_MultiplyAffineMatrices(matrix, rest, turn);
    TranslateMatrix(matrix, ((LevelActor *)obj)->position0.x, ((LevelActor *)obj)->position0.y, ((LevelActor *)obj)->position0.z);
    Graphu64_TransformPoints(matrix, corners, corners, 8);
    if (shape->flags & 1) {
        bottom = ((ActorMotion *)floor)->end.y - ((ActorMotion *)floor)->height;
        lift = bottom;
        corners[4].y = bottom;
        corners[5].y = bottom;
        corners[6].y = bottom;
        corners[7].y = bottom;
    }
}

/* 80241940_2.CPP */




extern f32 CCollision_GetSurfaceHeight(SurfaceHit *, f32, f32);

struct CCollisionInfo2_t;

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);


extern void Plane_BuildBoxFace5(SurfaceHit *, RayCornerBounds *);
extern void Plane_BuildBoxFace4(SurfaceHit *, RayCornerBounds *);
extern void Plane_BuildBoxFace3(SurfaceHit *, RayCornerBounds *);
extern void Plane_BuildBoxFace2(SurfaceHit *, RayCornerBounds *);
extern void Plane_BuildBoxFace1(SurfaceHit *, RayCornerBounds *);
extern void Plane_BuildBoxFace0(SurfaceHit *, RayCornerBounds *);
extern s32 CCollision_TestSegmentDisk(ActorMotion *, SurfaceHit *, CVector3 *, f32, s32);
extern s32 CCollision_TestSegmentPolygon(ActorMotion *, SurfaceHit *, s32);
extern s32 CCollision_TestRayCylinder(ActorMotion *, CVector3 *, f32, f32, f32, s32, SurfaceHit *, s32);
void CPlatformCollision_PushActorFromBox(ActorMotion *actor, LevelActor *owner, RayCornerBounds *bounds, SurfaceHit *query, LevelActor *input) {
    CollisionResult collision;
    CVector3 next;
    f32 hit_y;
    f32 extent0;
    f32 extent1;
    f32 extent2;
    f32 extent3;
    CollisionResult *saved_collision;
    s32 hit;

    if (actor->velocity.y > 0.0f) {
        query->type = 3;
        Plane_BuildBoxFace0(query, bounds);
        if (CCollision_TestSegmentPolygon(actor, query, 0)) {
            saved_collision = g_collisionCurrentActor;
            g_collisionCurrentActor = &collision;
            hit_y = CCollision_GetSurfaceHeight(query, input->position0.x, input->position0.z);
            input->attached = owner;
#line 172
            extent0 = InstHdr_GetActorReach(input);
            extent1 = Gobjinst_GetActorRadius(input);
            extent2 = Gobjinst_GetActorHeight(input);
            extent3 = InstHdr_GetActorBaseOffset(input);
            next.x = input->position0.x;
            next.y = hit_y + g_platformCollisionHeightOffsets[0];
            next.z = input->position0.z;
            if (Unicol_SweepActorMotion(input, input->position0, next, &g_playerCollisionProbe,
                              extent0, extent1, extent2, extent3)) {
                ActorMotion_StoreNearestSurfaceHit(actor, query);
                actor->flags |= 8;
                input->motionState |= 0x10;
            } else {
                input->position0.y = next.y;
                if (input->position1.y < 0.0f) input->position1.y = 0.0f;
                {
                    s32 flags = actor->flags;
                    actor->flags = flags | 0x20;
                    if (input->kind == 1 && (input->flags & 0x300000))
                        actor->flags = flags | 0x60;
                }
                input->motionState = (input->motionState & ~3) | 2;
            }
            g_collisionCurrentActor = saved_collision;
        }
    }
    if (actor->velocity.y < 0.0f) {
        query->type = 2;
        Plane_BuildBoxFace1(query, bounds);
        if (CCollision_TestSegmentPolygon(actor, query, 1)) {
            actor->flags |= 8;
            input->motionState |= 0x10;
        }
    }
    if (actor->velocity.x != 0.0f || actor->velocity.z != 0.0f) {
        query->type = 3;
        Plane_BuildBoxFace2(query, bounds);
        hit = CCollision_TestSegmentPolygon(actor, query, 1);
        Plane_BuildBoxFace3(query, bounds);
        hit |= CCollision_TestSegmentPolygon(actor, query, 1);
        Plane_BuildBoxFace4(query, bounds);
        hit |= CCollision_TestSegmentPolygon(actor, query, 1);
        Plane_BuildBoxFace5(query, bounds);
        hit |= CCollision_TestSegmentPolygon(actor, query, 1);
        if (hit) {
            actor->flags |= 8;
            Graphu64_AddVec3(&input->position1,
                          &input->position1,
                          &actor->velocity);
        }
    }
}

void CPlatformCollision_PushActorFromCylinder(ActorMotion *actor, LevelActor *owner, RayCornerBounds *bounds, SurfaceHit *query, LevelActor *input) {
    CollisionResult collision;
    CVector3 next;
    f32 hit_y;
    f32 extent0;
    f32 extent1;
    f32 extent2;
    f32 extent3;
    f32 height;
    CollisionResult *saved_collision;
    void *entry;
    void *owner_data;

    owner_data = &((LevelActor *)owner)->position0;
    entry = &(((ActorDefinitionHeader *)(owner->definition)))->flags;
#line 240
    height = ((CollisionShapeDefinition *)entry)->radius + Gobjinst_GetActorRadius(input);
    if (actor->velocity.y > 0.0f) {
        query->type = 3;
        Plane_BuildBoxFace0(query, bounds);
        if (CCollision_TestSegmentDisk(actor, query, owner_data, height, 0)) {
            saved_collision = g_collisionCurrentActor;
            g_collisionCurrentActor = &collision;
            hit_y = CCollision_GetSurfaceHeight(query, input->position0.x, input->position0.z);
            input->attached = owner;
#line 249
            extent0 = InstHdr_GetActorReach(input);
            extent1 = Gobjinst_GetActorRadius(input);
            extent2 = Gobjinst_GetActorHeight(input);
            extent3 = InstHdr_GetActorBaseOffset(input);
            next.x = input->position0.x;
            next.y = hit_y + g_platformCollisionHeightOffsets[1];
            next.z = input->position0.z;
            if (Unicol_SweepActorMotion(input, input->position0, next, &g_playerCollisionProbe,
                              extent0, extent1, extent2, extent3)) {
                ActorMotion_StoreNearestSurfaceHit(actor, query);
                actor->flags |= 8;
                input->motionState |= 0x10;
            } else {
                input->position0.y = next.y;
                if (input->position1.y < 0.0f) input->position1.y = 0.0f;
                {
                    s32 flags = actor->flags;
                    actor->flags = flags | 0x20;
                    if (input->kind == 1 && (input->flags & 0x300000))
                        actor->flags = flags | 0x60;
                }
                input->motionState = (input->motionState & ~3) | 2;
            }
            g_collisionCurrentActor = saved_collision;
        }
    }
    if (actor->velocity.y < 0.0f) {
        query->type = 2;
        Plane_BuildBoxFace1(query, bounds);
        if (CCollision_TestSegmentDisk(actor, query, owner_data, height, 1)) {
            actor->flags |= 8;
            input->motionState |= 0x10;
        }
    }
    if (actor->velocity.x != 0.0f || actor->velocity.z != 0.0f) {
        query->type = 3;
        if (CCollision_TestRayCylinder(actor, owner_data, height,
                          bounds->corners[0].y, bounds->corners[4].y,
                          1, query, 1)) {
            actor->flags |= 8;
            Graphu64_AddVec3(&input->position1,
                          &input->position1,
                          &actor->velocity);
        }
    }
}

void CPlatformCollision_TraceShape(ActorMotion *actor, LevelActor *owner) {
    SurfaceHit query;
    RayCornerBounds bounds;
    RayEntryBlock *definition;

    __builtin_memset(&query, 0, sizeof(query));

    definition = owner->definition;
#line 302
    if ((actor->motionSettings != &g_supportingPlatformCollisionQuery) && ((((Shape *)(actor->motionSettings)))->enabled != 0)) {
        f32 value;
        CVector3 *owner_data;

        CPlatformCollision_BuildWorldBounds(owner, &bounds, actor, ((LevelActor *)(actor->actor)));
        query.response = 0.0f;
        query.kind = 2;
        query.category = 0;
        query.flags = 0;
        query.input = owner;
        query.index = -1;
        switch (definition->kind) {
        case 1:
            owner_data = &((LevelActor *)owner)->position0;
            value = definition->value + actor->radius;
            if ((actor->velocity.x != query.response) || (actor->velocity.z != query.response)) {
                query.type = 3;
                CCollision_TestRayCylinder(actor, owner_data, value, bounds.corners[0].y,
                              bounds.corners[4].y, 1, &query, 1);
            }
            if (actor->velocity.y > 0.0f) {
                query.type = 2;
                Plane_BuildBoxFace1(&query, &bounds);
                CCollision_TestSegmentDisk(actor, &query, owner_data, value, 1);
            }
            if (actor->velocity.y < 0.0f) {
                query.type = 9;
                Plane_BuildBoxFace0(&query, &bounds);
                CCollision_TestSegmentDisk(actor, &query, owner_data, value, 1);
                return;
            }
            break;
        case 2:
        {
            f32 movement;
            f32 zero;

            movement = actor->velocity.y;
            zero = query.response;
            if (zero < movement) {
                query.type = 2;
                Plane_BuildBoxFace1(&query, &bounds);
                CCollision_TestSegmentPolygon(actor, &query, 1);
            }
            if ((actor->velocity.x != zero) || (actor->velocity.z != zero)) {
                query.type = 3;
                Plane_BuildBoxFace2(&query, &bounds);
                CCollision_TestSegmentPolygon(actor, &query, 1);
                Plane_BuildBoxFace3(&query, &bounds);
                CCollision_TestSegmentPolygon(actor, &query, 1);
                Plane_BuildBoxFace4(&query, &bounds);
                CCollision_TestSegmentPolygon(actor, &query, 1);
                Plane_BuildBoxFace5(&query, &bounds);
                CCollision_TestSegmentPolygon(actor, &query, 1);
            }
            if (actor->velocity.y < 0.0f) {
                query.type = 9;
                Plane_BuildBoxFace0(&query, &bounds);
                CCollision_TestSegmentPolygon(actor, &query, 1);
            }
            break;
        }
        }
    }
}

/* 80241940_3.CPP */
extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);

void CPlatformCollision_ProcessRiderMotion(ActorMotion *actor, LevelActor *input) {
    CVector3 saved_previous;
    CVector3 saved_position;
    CVector3 riderPosition;
    SurfaceHit query;
    RayCornerBounds bounds;
    LevelActor *owner;
    RayEntryBlock *definition;

    __builtin_memset(&query, 0, sizeof(query));

    owner = ((LevelActor *)(actor->actor));
    definition = owner->definition;
    if (actor->motionSettings->dwFlags & 0x40000) {
        riderPosition = input->position0;
        saved_previous = actor->start;
        saved_position = actor->end;
        actor->start = riderPosition;
        Graphu64_SubtractVectors(&actor->end, &riderPosition, &actor->velocity);
        query.response = 0.0f;
        query.kind = 1;
        query.category = 0;
        query.flags = 0;
        ((query.input) = (input));
#line 401
        query.index = -1;
        CPlatformCollision_BuildWorldBounds(owner, &bounds, actor, input);
#line 403
        switch (definition->kind) {
        case 1:
            CPlatformCollision_PushActorFromCylinder(actor, owner, &bounds, &query, input);
            break;
        case 2:
            CPlatformCollision_PushActorFromBox(actor, owner, &bounds, &query, input);
            break;
        }
        actor->start = saved_previous;
        actor->end = saved_position;
    }
}

struct CCollisionInfo2_t;

void CPlatformCollision_LiftActorToSurface(ActorMotion *actor, void *owner, LevelActor *input, SurfaceHit *query) {
    CollisionResult collision;
    CVector3 next;
    f32 hit_y;
    f32 extent0;
    f32 extent1;
    f32 extent2;
    f32 extent3;
    CollisionResult *saved_collision;

    saved_collision = g_collisionCurrentActor;
    g_collisionCurrentActor = &collision;
    hit_y = CCollision_GetSurfaceHeight(query, input->position0.x, input->position0.z);
    input->attached = owner;
#line 432
    extent0 = InstHdr_GetActorReach(input);
    extent1 = Gobjinst_GetActorRadius(input);
    extent2 = Gobjinst_GetActorHeight(input);
    extent3 = InstHdr_GetActorBaseOffset(input);
    next.x = input->position0.x;
    next.y = hit_y + g_platformCollisionHeightClearance;
    next.z = input->position0.z;
    if (Unicol_SweepActorMotion(input, input->position0, next, &g_playerCollisionProbe,
                      extent0, extent1, extent2, extent3)) {
        ActorMotion_StoreNearestSurfaceHit(actor, query);
        actor->flags |= 8;
        input->motionState |= 0x10;
    } else {
        input->position0.y = next.y;
        if (input->position1.y < 0.0f) input->position1.y = 0.0f;
        {
            s32 flags = actor->flags;
            actor->flags = flags | 0x20;
            if (input->kind == 1 && (input->flags & 0x300000))
                actor->flags = flags | 0x60;
        }
        input->motionState = (input->motionState & ~3) | 2;
    }
    g_collisionCurrentActor = saved_collision;
}
