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
#include <stdlib.h>

/**
 * Traces one part of a collision element mesh against the sweep in the context.
 * The corners point at the live float vertices of the pack model so a hit still refers to the mesh. A part whose
 * material is double sided traces its triangles both ways, as the sweep kinds 1, 7 and 8 do.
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
    if (part->material >= model->material_count) {
        G_Fatal("collision part %u names material %u of %u", (unsigned)index, (unsigned)part->material,
                (unsigned)model->material_count);
    }
    ActorMotion *ray = context->ray;
    /* Bit 4 of the query flags marks a double sided surface, which is a material that culls nothing. */
    context->flags = model->materials[part->material].cull_mode == 0 ? 4u : 0u;
    const int reverse = (context->flags & 4) || context->kind == 1 || context->kind == 7 || context->kind == 8;
    for (u32 i = 0; i < part->index_count; i += 3) {
        CollisionVertex vertices[3];
        CollisionVertex *triangle[] = {vertices, vertices + 1, vertices + 2};
        for (u32 corner = 0; corner < 3; ++corner) {
            const u32 v = model->indices[part->first_index + i + corner];
            const float *source = model->vertices[v].position;
            CollisionVertex *vertex = triangle[corner];
            CVector3 point;
            ((vertex->position) = ((void *)source));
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
            vertex->clipFlags |= Clip_BeyondPositive(&vertex->z, &ray->sweepExtentLast) << 4;
            vertex->clipFlags |= Clip_BeyondNegative(&vertex->z, &context->reach) << 5;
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
extern void Graphu64_CrossVectors(CVector3*,CVector3*,CVector3*);

void PolyCol_TraceMeshTriangle(ContextB0 *mesh,CollisionVertex **points) {
    extern s32 CCollision_TestSegmentPolygon(ActorMotion*,PolygonCCollisionTestSegmentPolygon*,s32);
    CVector3 vertex;
    CVector3 edgeA;
    CVector3 edgeB;
    Polygon polygon;
    CVector3 offset;
    CCollisionInfo2_t *surface;
    ActorMotion *ray;
    s32 i;
    s32 byteOffset;
    s32 sideType;
    CollisionVertex **cursor;
    Polygon *base;
    f32 shift;
    f32 px=points[1]->x;
    f32 p0x=points[0]->x;
    f32 py=points[1]->y;
    if (0.0f <= (px-p0x)*(points[2]->y-py) - (py-points[0]->y)*(points[2]->x-px)) return;
    __builtin_memset(&polygon, 0, sizeof(polygon));
    i=0;
    base=&polygon;
    /* Vertex storage starts at 0x18 in the shared collision query. */
    byteOffset=24;
    cursor=points;
    ray=mesh->ray;
    polygon.vertexCount=3;
    do {
        const float *position=((const float *)((*cursor)->position));
#line 122
        vertex.x=position[0];
        vertex.y=position[1];
        vertex.z=position[2];
        Graphu64_TransformPoint((f32 *)((PlacedProp *)(mesh->element))->matrix,&vertex,(char *)base+byteOffset);
#line 126
        byteOffset+=(s32)sizeof(polygon.vertices[0]);
        cursor++;
        i++;
    } while(i<3);
    Graphu64_SubtractVectors(&edgeA,&polygon.vertices[1],&polygon.vertices[0]);
    Graphu64_SubtractVectors(&edgeB,&polygon.vertices[2],&polygon.vertices[1]);
    Graphu64_CrossVectors(&polygon.normal,&edgeB,&edgeA);
    Graphu64_NormalizeVec3(&polygon.normal);
    surface=ray->motionSettings;
    polygon.input=mesh->element;
    polygon.index=-1;
    polygon.category=mesh->kind;
    polygon.flags=mesh->flags;
    switch(mesh->kind) {
    case 1: case 7: case 8: {
        if(!(surface->dwFlags&8)) return;
        if(surface->dwFlags&0x80000) return;
        polygon.type=6;
        polygon.response=surface->WaterFriction;
        polygon.kind=7;
        CCollision_TestSegmentPolygon(ray,&polygon,1);
        polygon.type=5;
        polygon.kind=(surface->dwFlags&0x100000)?7:surface->GroundBehavior;
        if(polygon.normal.y!=0.0f) shift=ray->heightMargin;
        else shift=0.0f;
        i=0;
        do {
            polygon.vertices[i].y += shift;
            i++;
        } while(i<3);
        break;
    }
    default: {
        if(polygon.normal.y<0.0f) {
            if(-polygon.normal.y<g_collisionDownwardNormalThreshold) goto flatFace;
        } else if(polygon.normal.y<g_collisionUpwardNormalThreshold) {
flatFace:
            polygon.type=((ray->flags&0x1000) || !(mesh->flags&0x10000000)) ? 3 : 4;
            polygon.response=0.0f;
            polygon.kind=surface->WallBehavior;
            goto dispatch;
        }
        sideType=2;
        if(!(polygon.normal.y<0.0f)) sideType=1;
        polygon.type=sideType;
        polygon.response=surface->GroundFriction;
        polygon.kind=surface->GroundBehavior;
        break;
    }
    }
dispatch:
    if((u32)(polygon.type-5)<2) {
        CCollision_TestOffsetPolygon(ray,0,ray->sweepExtentFirst,&polygon,1);
    } else if(ray->sweepExtentFirst==0.0f && ray->radius==0.0f) {
        CCollision_TestSegmentPolygon(ray,&polygon,1);
    } else {
        offset.x=0.0f;
        offset.y=ray->sweepExtentFirst;
        offset.z=0.0f;
        i=mesh->segments;
        while(--i!=-1) {
            if(i==mesh->segments-1) {
                if(polygon.type==2) goto skipSweep;
                goto sweep;
            } else if(i==0) {
                if(polygon.type==1) goto skipSweep;
                goto sweep;
            } else if((u32)(polygon.type-1)>=2) {
sweep:
                CCollision_TestOffsetPolygon(ray,&offset,ray->sweepExtentFirst,&polygon,1);
            }
skipSweep:
            offset.y+=mesh->step;
        }
    }
}
