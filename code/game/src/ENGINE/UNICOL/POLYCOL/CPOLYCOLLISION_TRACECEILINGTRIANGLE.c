#include "include_asm.h"
#include "ANIM/RAY180.H"
#include "TYPES.H"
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
#include "ANIM/CPOLYCOLLISION_TRACECEILINGTRIANGLE.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "assets/pack_model.h"
#include "qcommon/com_opaque.h"

extern void Graphu64_MultiplyAffineMatrices(void *, void *, void *);



extern void CPlane_BuildTriangleNormal(SurfaceHit *query);

/** Swap two pairs of words. */
void CPolyCollision_SwapHits(void *left, void *right) {
    MoTechSweepHit *leftHit = (MoTechSweepHit *)left;
    MoTechSweepHit *rightHit = (MoTechSweepHit *)right;
    MoTechSweepHit temporary = *leftHit;
    *leftHit = *rightHit;
    *rightHit = temporary;
}

s32 CPolyCollision_CompareHitFractions(void *left, void *right) {
    MoTechSweepHit *a = (MoTechSweepHit *)left;
    MoTechSweepHit *b = (MoTechSweepHit *)right;
    s32 order;
    order = 1;
    if (a->at < b->at) {
        order = -1;
    }
    return order;
}

void CPolyCollision_TraceElementMesh(void *contextAddress) {
    ContextB0 *ctx = contextAddress;
    PlacedProp *collisionElement = (PlacedProp *)ctx->element;
    void **meshResource = (void **)collisionElement->loadedResource;
    if (meshResource != 0) {
        Graphu64_MultiplyAffineMatrices(&ctx->transform, (f32 *)(void *)collisionElement->matrix, &ctx->matrix);
        const uint32_t key = Geometry_ModelBlockKey(*(void **)meshResource);
        const Pack_Model *meshData = Geometry_ModelPack(key);
        const s32 partCount = (s32)meshData->part_count;
        for (s32 index = 0; index < partCount; index++) {
            PolyCol_TraceMeshPart(contextAddress, Com_Opaque(meshData), (u32)index);
        }
    }
}

void CPolyCollision_TraceCeilingTriangle(ActorMotion *actor) {
    extern s32 CCollision_TestSegmentPolygon(ActorMotion *, SurfaceHit *, s32);
    SurfaceHit query;
    u8 *data;
    CCollisionInfo2_t *flags;
    const Shared_Surface *resource;
    s32 i;
    f32 height;

    __builtin_memset(&query, 0, sizeof(query));

    data = (u8 *)actor->floorPolygon;
    flags = actor->motionSettings;
    if (data != 0) {
        resource = Scene_GetModelRecordByIndexPointer(&g_world, actor->floorPolygon);
        if (resource != 0) {
          if ((flags->dwFlags & 8u) != 0) {
           if ((flags->dwFlags & 0x100000u) == 0) {
            query.vertexCount = 3;
            for (i = 0; i < 3; i++) {
                CollisionBuildVertex *vtx = ((CollisionBuildVertex *)(((CollisionBuildTriangle *)(void *)data)->fields.v[i]));
                query.vertices[2 - i].x = vtx->x;
                query.vertices[2 - i].y = vtx->ceiling +
                                         actor->heightMargin;
                query.vertices[2 - i].z = vtx->z;
#line 90
            }
            CPlane_BuildTriangleNormal(&query);
            height = query.normal.y;
            if ((0.10000000149011612f) < height) {
                query.type = 5;
                query.response = flags->WaterFriction;
                query.kind = (u8)flags->GroundBehavior;
                query.input = 0;
                query.index = -1;
                query.flags = 0;
                if (((u32)resource->flags & 0x400000u) != 0) {
                    query.category = 7;
                } else if ((resource->flags52 & 0x80u) != 0) {
                    query.category = 8;
                } else {
                    query.category = 1;
                }
                CCollision_TestSegmentPolygon(actor, &query, 1);
            }
           }
          }
        }
    }
}
