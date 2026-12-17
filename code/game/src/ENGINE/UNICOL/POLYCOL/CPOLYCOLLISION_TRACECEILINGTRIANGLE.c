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
#include "RENDER/SETN64_GETPACKSECTION.H"

extern void Graphu64_MultiplyAffineMatrices(void *, void *, void *);


extern void *Scene_GetModelRecordByIndexPointer(Shared_World *, u16 *);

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
    s32 *displayListTable;
    s32 displayListCount;
    s32 index;

#if __SIZEOF_POINTER__ > 4
    collisionElement = GUEST_GET(((ContextB0 *)contextAddress)->element, void *);
#else
#line 50
    collisionElement = ((ContextB0 *)contextAddress)->element;
#endif
#line 51
#if __SIZEOF_POINTER__ > 4
    meshResource = GUEST_GET(((ElementE8 *)collisionElement)->resource, void **);
#else
#line 51
    meshResource = ((ElementE8 *)collisionElement)->resource;
#endif
#line 52
    if (meshResource != 0) {
        Graphu64_MultiplyAffineMatrices(&((ContextB0 *)contextAddress)->transform, &((ElementE8 *)collisionElement)->transform, &((ContextB0 *)contextAddress)->matrix);
#if __SIZEOF_POINTER__ > 4
        meshData = GUEST_GET(*(N64cGuestPtr *)meshResource, void *);
#else
        meshData = *meshResource;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((ContextB0 *)contextAddress)->vertices, SetN64_GetPackSection(meshData, 0));
#else
#line 55
        ((ContextB0 *)contextAddress)->vertices = SetN64_GetPackSection(meshData, 0);
#endif
#line 56
        displayListTable = SetN64_GetPackSection(meshData, 2);
        displayListCount = *displayListTable;
        index = 0;
        if (displayListCount > 0) {
            do {
                PolyCol_TraceMeshDisplayList(contextAddress, SetN64_GetPackSection((void *) displayListTable, index));
                index += 1;
            } while (index < displayListCount);
        }
    }
}

void CPolyCollision_TraceCeilingTriangle(ActorB0 *actor) {
    extern s32 CCollision_TestSegmentPolygon(ActorB0 *, QueryE0 *, s32);
    QueryE0 query;
    u8 *data;
    s32 *flags;
    void *resource;
    s32 i;
    f32 height;

    __builtin_memset(&query, 0, sizeof(query));

#if __SIZEOF_POINTER__ > 4
    data = GUEST_GET(actor->data, u8 *);
#else
#line 77
    data = actor->data;
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
    flags = GUEST_GET(actor->flags, s32 *);
#else
#line 78
    flags = actor->flags;
#endif
#line 79
    if (data != 0) {
        resource = Scene_GetModelRecordByIndexPointer(&g_world, (u16 *)data);
        if (resource != 0) {
          if ((*flags & 8) != 0) {
           if ((*flags & 0x100000) == 0) {
            query.word14 = 3;
            for (i = 0; i < 3; i++) {
#if __SIZEOF_POINTER__ > 4
                CollisionBuildVertex *vtx = GUEST_GET(((CollisionBuildTriangle *)data)->fields.v[i], CollisionBuildVertex *);
                query.vectors[2 - i].x = vtx->x;
                query.vectors[2 - i].y = vtx->ceiling +
                                         actor->height;
                query.vectors[2 - i].z = vtx->z;
#else
#line 86
                query.vectors[2 - i].x = ((CollisionBuildTriangle *)data)->fields.v[i]->x;
                query.vectors[2 - i].y = ((CollisionBuildTriangle *)data)->fields.v[i]->ceiling +
                                         actor->height;
                query.vectors[2 - i].z = ((CollisionBuildTriangle *)data)->fields.v[i]->z;
#endif
#line 90
            }
            CPlane_BuildTriangleNormal(&query);
            height = query.result.y;
            if ((0.10000000149011612f) < height) {
                query.word0 = 5;
                query.word4 = ((CCollisionInfo2_t *)flags)->WaterFriction;
                query.word8 = ((CCollisionInfo2_t *)flags)->GroundBehavior;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(query.input, 0);
#else
#line 97
                query.input = 0;
#endif
#line 98
                query.index = -1;
                query.word10 = 0;
                if ((((Shared_Surface *)resource)->flags & 0x400000) != 0) {
                    query.wordC = 7;
                } else if ((((Shared_Surface *)resource)->flags52 & 0x80) != 0) {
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
