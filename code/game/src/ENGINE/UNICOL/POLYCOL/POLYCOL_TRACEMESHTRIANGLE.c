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
#include "RENDER/GEOMETRY_MODEL.H"
#include "qcommon/com_opaque.h"
#include "qcommon/com_tritree.h"
#include <math.h>
#include <stdlib.h>

static inline MoTechVec3 engine_point(const CVector3 *point) {
    return motech_vec3(point->x, point->y, point->z);
}

/* The stacked spheres that cover the height of a motion. */
static void set_segments(ContextB0 *context, const ActorMotion *ray) {
    if (ray->sweepExtentFirst == 0.0f) {
        context->segments = 1;
        context->step = 1.0f;
        return;
    }
    const s32 wanted = (s32) (ray->height / ray->sweepExtentFirst) + 1;
    const s32 segments = wanted < 2 ? 2 : wanted;
    context->segments = segments;
    context->step = (ray->height - 2.0f * ray->sweepExtentFirst) / (f32) (segments - 1);
}

/* The rounding of a contact in the units of a level, which span some ten thousand. */
static const f32 k_touchMargin = 1.0f;

void PolyCol_StartSweep(ContextB0 *context, ActorMotion *ray) {
    context->ray = ray;
    context->start = &ray->start;
    context->end = &ray->end;
    context->reach = ray->distance * ray->blend + ray->sweepExtentLast;
    set_segments(context, ray);
    const MoTechSweepBody body = {
        .radius = ray->sweepExtentFirst,
        .low = ray->sweepExtentFirst,
        .high = ray->sweepExtentFirst + (f32) (context->segments - 1) * context->step,
        .slack = g_collisionSlackThreshold * fmaxf(g_collisionSlackThresholdFactors_de[0], g_collisionSegmentPolygonSlackFactor),
        .margin = k_touchMargin,
    };
    context->touchable = motech_sweep_box(engine_point(&ray->start), engine_point(&ray->end), body);
}

/* One coordinate of a corner in the view along the sweep. */
static inline f32 view_axis(const ContextB0 *context, const float *corner, int axis) {
    return context->transform.m[0][axis] * corner[0] + context->transform.m[1][axis] * corner[1] +
        context->transform.m[2][axis] * corner[2] + context->transform.m[3][axis];
}

/* Brings the corners of a triangle into the view along the sweep, one axis at a time. Tells whether the triangle lies past no side
 * of the sweep: the first axis that has all corners past one side ends it. */
static bool view_triangle(const ContextB0 *context, CollisionVertex *vertices) {
    ActorMotion *const ray = context->ray;
    f32 *const extent = &ray->sweepExtentLast;
    f32 reach = context->reach;
    u32 past = ~0U;
    for (int i = 0; i < 3; ++i) {
        vertices[i].x = view_axis(context, vertices[i].position, 0);
        past &= Clip_AxisOutside(&vertices[i].x, extent, 0);
    }
    if (past != 0) {
        return false;
    }
    past = ~0U;
    for (int i = 0; i < 3; ++i) {
        vertices[i].y = view_axis(context, vertices[i].position, 1);
        past &= Clip_AxisOutside(&vertices[i].y, extent, 0);
    }
    if (past != 0) {
        return false;
    }
    past = ~0U;
    for (int i = 0; i < 3; ++i) {
        vertices[i].z = view_axis(context, vertices[i].position, 2);
        past &= Clip_BeyondPositive(&vertices[i].z, extent) | Clip_BeyondNegative(&vertices[i].z, &reach) << 1U;
    }
    return past == 0;
}

static bool is_water(s32 kind) {
    return kind == 1 || kind == 7 || kind == 8;
}

/* Sends one triangle of a part that is not past a side of the sweep to the exact test, both ways round when it stops from behind. */
static void trace_corners(ContextB0 *context, const Pack_Model *model, const uint16_t *corners, bool reverse) {
    CollisionVertex vertices[3];
    CollisionVertex *triangle[] = {vertices, vertices + 1, vertices + 2};
    for (u32 corner = 0; corner < 3; ++corner) {
        vertices[corner].position = Com_Opaque(model->vertices[corners[corner]].position);
    }
    if (!view_triangle(context, vertices)) {
        return;
    }
    PolyCol_TraceMeshTriangle(context, triangle);
    if (reverse) {
        triangle[0] = vertices + 2;
        triangle[2] = vertices;
        PolyCol_TraceMeshTriangle(context, triangle);
    }
}

/* Walks the boxes of one part, which leave out the runs of triangles that lie past one side of the sweep. The rest go to the exact
 * test in the order of the mesh. A part flagged double sided traces its triangles both ways, as the sweep kinds 1, 7 and 8 do. */
static void trace_part(ContextB0 *context, const Com_TriView *view, const Geometry_Solid *solid, u32 index) {
    const Pack_Model *model = solid->model;
    const Pack_ModelPart *part = &model->parts[index];
    const Com_TriTree *tree = &solid->trees[index];
    /* The flag word of the part: 4 marks a double sided surface, 0x10000000 a wall to climb, and the top bits its surface. */
    context->flags = part->flags;
    const bool reverse = ((u32)context->flags & 4U) != 0U || is_water(context->kind);
    for (u32 node = 0; node < tree->count;) {
        if (Com_TriViewMisses(view, &tree->nodes[node])) {
            node = tree->nodes[node].past;
            continue;
        }
        const u32 end = Com_TriLeafEnd(tree, node);
        for (u32 i = Com_TriLeafFirst(tree, node); i < end; ++i) {
            trace_corners(context, model, &model->indices[part->first_index + (size_t)i * 3u], reverse);
        }
        ++node;
    }
}

/**
 * Traces a collision element mesh against the sweep in the context, part by part.
 * The corners point at the live float vertices of the pack model so a hit still refers to the mesh.
 * @param context Collision query holding the sweep, the element transform and the reach.
 * @param solid The element mesh and its trees.
 */
void PolyCol_TraceMesh(ContextB0 *context, const Geometry_Solid *solid) {
    const f32 extent = ((const ActorMotion *)context->ray)->sweepExtentLast;
    const f32 low[3] = {-extent, -extent, -context->reach}, high[3] = {extent, extent, extent};
    Com_TriView view;
    Com_TriViewStart(&view, context->transform.m, low, high, solid->reach);
    for (u32 index = 0; index < solid->model->part_count; ++index) {
        trace_part(context, &view, solid, index);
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
    CVector3 corners[3];
    CVector3 edgeA;
    CVector3 edgeB;
    SurfaceHit polygon;
    ActorMotion *ray;
    f32 px=points[1]->x;
    f32 p0x=points[0]->x;
    f32 py=points[1]->y;

    if (0.0f <= (px-p0x)*(points[2]->y-py) - (py-points[0]->y)*(points[2]->x-px)) return;
    for (s32 i = 0; i < 3; i++) {
        Graphu64_TransformPoint((f32 *)(void *)((PlacedProp *)(mesh->element))->matrix,points[i]->position,&corners[i]);
    }
    /* Water is raised after this, so it goes to the exact test. */
    if (!is_water(mesh->kind) && motech_sweep_misses(&mesh->touchable, engine_point(&corners[0]), engine_point(&corners[1]), engine_point(&corners[2]))) return;
    __builtin_memset(&polygon, 0, sizeof(polygon));
    ray=mesh->ray;
    polygon.vertexCount=3;
    __builtin_memcpy(polygon.vertices, corners, sizeof corners);
    Graphu64_SubtractVectors(&edgeA,&corners[1],&corners[0]);
    Graphu64_SubtractVectors(&edgeB,&corners[2],&corners[1]);
    Graphu64_CrossVectors(&polygon.normal,&edgeB,&edgeA);
    Graphu64_NormalizeVec3(&polygon.normal.x);
    const CCollisionInfo2_t *surface=ray->motionSettings;
    polygon.input=mesh->element;
    polygon.index=-1;
    polygon.category=mesh->kind;
    polygon.flags=mesh->flags;
    if (!is_water(mesh->kind)) {
        set_solid_response(mesh, surface, &polygon);
    } else if (!trace_water(ray, surface, &polygon)) {
        return;
    }
    trace_polygon(mesh, &polygon);
}
