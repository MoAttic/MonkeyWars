#include "include_asm.h"
#include "TYPES.H"
#include "ANIM/RAY180.H"
#include "RENDER/GETPACKSECTION.H"
#include "ANIM/COLLISION_TRACE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/WORLD.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/OBJB.H"
#include "COMMON/TRIPLE.H"
#include "ANIM/CCOLLISION_TESTOFFSETPOLYGON.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"

#include "assets/pack_model.h"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_opaque.h"
#include <stdlib.h>

/**
 * Traces one part of a collision element mesh against the sweep in the context.
 * The corners point at the live float vertices of the pack model so a hit still refers to the mesh. A part flagged
 * double sided traces its triangles both ways, as the sweep kinds 1, 7 and 8 do.
 * @param context Collision query holding the sweep, the element transform and the reach.
 * @param mesh The element mesh, a loaded Pack_Model.
 * @param index Part index inside the model.
 */
void PolyCol_TraceMeshPart(ContextB0 *context, void *mesh, u32 index) {
    const Pack_Model *model = mesh;
    if (model == NULL || index >= model->part_count) {
        G_Fatal("collision part %u is not in a mesh of %u parts", (unsigned)index,
                model != NULL ? (unsigned)model->part_count : 0u);
    }
    const Pack_ModelPart *part = &model->parts[index];
    ActorMotion *ray = context->ray;
    /* The flag word of the part: 4 marks a double sided surface, 0x10000000 a wall to climb, and the top bits its surface. */
    context->flags = part->flags;
    const bool water = context->kind == 1 || context->kind == 7 || context->kind == 8;
    const int reverse = ((u32)context->flags & 4U) || water;
    for (u32 i = 0; i < part->index_count; i += 3) {
        CollisionVertex vertices[3];
        CollisionVertex *triangle[] = {vertices, vertices + 1, vertices + 2};
        for (u32 corner = 0; corner < 3; ++corner) {
            const u32 v = model->indices[part->first_index + i + corner];
            const float *source = model->vertices[v].position;
            CollisionVertex *vertex = triangle[corner];
            CVector3 point;
            ((vertex->position) = Com_Opaque(source));
            point.x = source[0];
            point.y = source[1];
            point.z = source[2];
            vertex->x = context->transform.m[0][0] * point.x + context->transform.m[1][0] * point.y +
                context->transform.m[2][0] * point.z + context->transform.m[3][0];
            vertex->clipFlags = Clip_AxisOutside(&vertex->x, &ray->sweepExtentLast, 0);
            vertex->y = context->transform.m[0][1] * point.x + context->transform.m[1][1] * point.y +
                context->transform.m[2][1] * point.z + context->transform.m[3][1];
            vertex->clipFlags |= Clip_AxisOutside(&vertex->y, &ray->sweepExtentLast, 2);
            vertex->z = context->transform.m[0][2] * point.x + context->transform.m[1][2] * point.y +
                context->transform.m[2][2] * point.z + context->transform.m[3][2];
            vertex->clipFlags |= Clip_BeyondPositive(&vertex->z, &ray->sweepExtentLast) << 4u;
            vertex->clipFlags |= Clip_BeyondNegative(&vertex->z, &context->reach) << 5u;
        }
        if (vertices[0].clipFlags & vertices[1].clipFlags & vertices[2].clipFlags)
            continue;
        PolyCol_TraceMeshTriangle(context, triangle);
        if (reverse) {
            triangle[0] = vertices + 2;
            triangle[2] = vertices;
            PolyCol_TraceMeshTriangle(context, triangle);
        }
    }
}

/* 80241940_5.CPP */
extern s32 CCollision_TestSegmentPolygon(ActorMotion*,SurfaceHit*,s32);
extern void Graphu64_CrossVectors(CVector3*,CVector3*,CVector3*);

/* Tests a water surface and the floor under it. Tells whether the floor polygon goes on to be traced. */
static bool trace_water(ActorMotion *ray, const CCollisionInfo2_t *surface, SurfaceHit *polygon) {
    if (!((u32)surface->dwFlags & 8U) || ((u32)surface->dwFlags & 0x80000U)) {
        return false;
    }
    polygon->type = 6;
    polygon->response = surface->WaterFriction;
    polygon->kind = 7;
    CCollision_TestSegmentPolygon(ray, polygon, 1);
    polygon->type = 5;
    polygon->kind = ((u32)surface->dwFlags & 0x100000U) ? 7 : (u8)surface->GroundBehavior;
    const f32 shift = polygon->normal.y != 0.0f ? ray->heightMargin : 0.0f;
    for (s32 i = 0; i < 3; i++) {
        polygon->vertices[i].y += shift;
    }
    return true;
}

static bool is_flat_face(f32 normalY) {
    if (normalY < 0.0f) {
        return -normalY < g_collisionDownwardNormalThreshold;
    }
    return normalY < g_collisionUpwardNormalThreshold;
}

/* Sets how a solid polygon answers: as a wall when it is flat against the side, else as floor or ceiling. */
static void set_solid_response(const ContextB0 *mesh, const CCollisionInfo2_t *surface, SurfaceHit *polygon) {
    if (is_flat_face(polygon->normal.y)) {
        const bool climbs = !(((u32)((const ActorMotion *)mesh->ray)->flags & 0x1000U) || !((u32)mesh->flags & 0x10000000U));
        polygon->type = climbs ? 4 : 3;
        polygon->response = 0.0f;
        polygon->kind = (u8)surface->WallBehavior;
        return;
    }
    polygon->type = polygon->normal.y < 0.0f ? 2 : 1;
    polygon->response = surface->GroundFriction;
    polygon->kind = (u8)surface->GroundBehavior;
}

/* Whether a stacked sweep of a height tests a polygon: the top skips type 2, the bottom type 1, the rest both. */
static bool layer_tests(s32 layer, s32 segments, u32 type) {
    if (layer == segments - 1) {
        return type != 2;
    }
    if (layer == 0) {
        return type != 1;
    }
    return type - 1u >= 2u;
}

static void trace_polygon(const ContextB0 *mesh, SurfaceHit *polygon) {
    ActorMotion *ray = mesh->ray;
    CVector3 offset;
    s32 i;

    if ((u32)(polygon->type - 5) < 2) {
        CCollision_TestOffsetPolygon(ray, 0, ray->sweepExtentFirst, polygon, 1);
        return;
    }
    if (ray->sweepExtentFirst == 0.0f && ray->radius == 0.0f) {
        CCollision_TestSegmentPolygon(ray, polygon, 1);
        return;
    }
    offset.x = 0.0f;
    offset.y = ray->sweepExtentFirst;
    offset.z = 0.0f;
    i = mesh->segments;
    while (--i != -1) {
        if (layer_tests(i, mesh->segments, (u32)polygon->type)) {
            CCollision_TestOffsetPolygon(ray, &offset, ray->sweepExtentFirst, polygon, 1);
        }
        offset.y += mesh->step;
    }
}

void PolyCol_TraceMeshTriangle(ContextB0 *mesh,CollisionVertex **points) {
    CVector3 vertex;
    CVector3 edgeA;
    CVector3 edgeB;
    SurfaceHit polygon;
    ActorMotion *ray;
    f32 px=points[1]->x;
    f32 p0x=points[0]->x;
    f32 py=points[1]->y;

    if (0.0f <= (px-p0x)*(points[2]->y-py) - (py-points[0]->y)*(points[2]->x-px)) return;
    __builtin_memset(&polygon, 0, sizeof(polygon));
    ray=mesh->ray;
    polygon.vertexCount=3;
    for (s32 i = 0; i < 3; i++) {
        const float *position=((const float *)(points[i]->position));
        vertex.x=position[0];
        vertex.y=position[1];
        vertex.z=position[2];
        Graphu64_TransformPoint((f32 *)(void *)((PlacedProp *)(mesh->element))->matrix,&vertex,&polygon.vertices[i]);
    }
    Graphu64_SubtractVectors(&edgeA,&polygon.vertices[1],&polygon.vertices[0]);
    Graphu64_SubtractVectors(&edgeB,&polygon.vertices[2],&polygon.vertices[1]);
    Graphu64_CrossVectors(&polygon.normal,&edgeB,&edgeA);
    Graphu64_NormalizeVec3(&polygon.normal.x);
    const CCollisionInfo2_t *surface=ray->motionSettings;
    polygon.input=mesh->element;
    polygon.index=-1;
    polygon.category=mesh->kind;
    polygon.flags=mesh->flags;
    switch(mesh->kind) {
    case 1: case 7: case 8:
        if (!trace_water(ray, surface, &polygon)) return;
        break;
    default:
        set_solid_response(mesh, surface, &polygon);
        break;
    }
    trace_polygon(mesh, &polygon);
}
