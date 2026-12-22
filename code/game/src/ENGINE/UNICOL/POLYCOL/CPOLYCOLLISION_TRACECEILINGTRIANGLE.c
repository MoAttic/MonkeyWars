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
#include "COMMON/OUTPUT.H"
#include "COMMON/OBJB.H"
#include "COMMON/TRIPLE.H"
#include "ANIM/CPOLYCOLLISION_TRACECEILINGTRIANGLE.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "RENDER/GETPACKSECTION.H"
#include "assets/pack_model.h"

extern void Graphu64_MultiplyAffineMatrices(void *, void *, void *);



extern void CPlane_BuildTriangleNormal(QueryE0 *query);

/** Swap two pairs of words. */
void CPolyCollision_SwapHits(Hit8 *leftHit, Hit8 *rightHit) {
    Hit8 temporary = *leftHit;
    *leftHit = *rightHit;
    *rightHit = temporary;
}

s32 CPolyCollision_CompareHitFractions(Hit8 *a, Hit8 *b) {
    s32 order;
    order = 1;
    if ((a->t) < (b->t)) {
        order = -1;
    }
    return order;
}

void CPolyCollision_TraceElementMesh(void *contextAddress) {
    void *collisionElement;
    void **meshResource;
    void *meshData;
    s32 partCount;
    s32 index;

    collisionElement = ((void *)(((ContextB0 *)contextAddress)->element));
#line 51
    meshResource = ((void **)(((ElementE8 *)collisionElement)->resource));
#line 52
    if (meshResource != 0) {
        Graphu64_MultiplyAffineMatrices(&((ContextB0 *)contextAddress)->transform, &((ElementE8 *)collisionElement)->transform, &((ContextB0 *)contextAddress)->matrix);
        meshData = ((void *)(*(void **)meshResource));
        partCount = (s32)((const Pack_Model *)meshData)->part_count;
        index = 0;
        if (partCount > 0) {
            do {
                PolyCol_TraceMeshPart(contextAddress, meshData, index);
                index += 1;
            } while (index < partCount);
        }
    }
}

void CPolyCollision_TraceCeilingTriangle(ActorMotion *actor) {
    extern s32 CCollision_TestSegmentPolygon(ActorMotion *, QueryE0 *, s32);
    QueryE0 query;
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
          if ((flags->dwFlags & 8) != 0) {
           if ((flags->dwFlags & 0x100000) == 0) {
            query.word14 = 3;
            for (i = 0; i < 3; i++) {
                CollisionBuildVertex *vtx = ((CollisionBuildVertex *)(((CollisionBuildTriangle *)data)->fields.v[i]));
                query.vectors[2 - i].x = vtx->x;
                query.vectors[2 - i].y = vtx->ceiling +
                                         actor->heightMargin;
                query.vectors[2 - i].z = vtx->z;
#line 90
            }
            CPlane_BuildTriangleNormal(&query);
            height = query.result.y;
            if ((0.10000000149011612f) < height) {
                query.word0 = 5;
                query.word4 = flags->WaterFriction;
                query.word8 = flags->GroundBehavior;
                query.input = 0;
                query.index = -1;
                query.word10 = 0;
                if ((resource->flags & 0x400000) != 0) {
                    query.wordC = 7;
                } else if ((resource->flags52 & 0x80) != 0) {
                    query.wordC = 8;
                } else {
                    query.wordC = 1;
                }
                CCollision_TestSegmentPolygon(actor, &query, 1);
            }
           }
          }
        }
    }
}

#if defined(VERSION_US)
unsigned int k_CpolycollisionTraceceilingtriangleEncodedWords[3] = {
    0x08000F00, 0x00000000, 0x0C6D5F44,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_CpolycollisionTraceceilingtriangleEncodedWordsBlock2[3] = {
    0x4F000000, 0x47800000, 0x4F000000,
};
#endif

#if defined(VERSION_DE)
float k_CpolycollisionTraceceilingtriangleEncodedWordsBlock1[3] = {
    -0.7071f, 204.79999f, 1.0f,
};
#endif
