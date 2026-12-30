#include "RENDER/RANGENODE.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/OBJB.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "include_asm.h"
#include "PORT/GAME_FAIL.H"
#include "ENGINE/GDYNLIGHT/GDYNLIGHT.H"

extern void Graphu64_ScaleVector(void *, void *, f32);

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

extern void *Scene_GetStridedWorldRecord(struct Shared_World *object, int index);

void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor);

void Gdynlight_AccumulateLightDirections(CDLight **lightList, CVector3 position,
                   CVector3 *left, f32 *remainingIntensity) {
    CVector3 delta;
    f32 deltaZ;
    f32 deltaY;
    f32 falloffFraction;
    f32 directionWeight;
    f32 lightRadius;
    f32 absoluteDeltaX;
    f32 distanceXY;
    f32 distanceXYZ;
    CDLight *node;
    u16 *radius_ptr;

    node = *lightList;
    if (node != 0) {
        do {
            if (node->m_bEnabled != 0) {
                absoluteDeltaX = position.x - (f32)node->x;
                radius_ptr = ((u16 *)(node->m_pROMLight));
                if (absoluteDeltaX < 0.0f) {
                    absoluteDeltaX = -absoluteDeltaX;
                }
                deltaY = position.y - (f32)node->y;
                if (deltaY < 0.0f) {
                    distanceXY = absoluteDeltaX - deltaY;
                } else {
                    distanceXY = absoluteDeltaX + deltaY;
                }
                deltaZ = position.z - (f32)node->z;
                if (deltaZ < 0.0f) {
                    distanceXYZ = distanceXY - deltaZ;
                } else {
                    distanceXYZ = distanceXY + deltaZ;
                }
                lightRadius = (f32)*radius_ptr;
                if (distanceXYZ < lightRadius) {
                    delta.x = (f32)node->x - position.x;
                    delta.y = (f32)node->y - position.y;
                    delta.z = (f32)node->z - position.z;
                    falloffFraction = g_dynamicLightFalloffUnit - (distanceXYZ / lightRadius);
                    Graphu64_NormalizeVec3(&delta.x);
                    directionWeight = falloffFraction * g_dynamicLightDirectionScale;
                    Graphu64_ScaleVector(&delta, &delta, directionWeight);
                    Graphu64_AddVec3(left, left, &delta);
                    *remainingIntensity -= directionWeight;
                }
            }
            node = (CDLight *)node->m_pNext;
        } while (node != 0);
    }
}

void *Gdynlight_AllocateWorldLight(void *intrusiveList, s32 index) {
    const struct StridedTable *table = (const struct StridedTable *)g_world.records;

    /* An effect names its light by index, and the node keeps a pointer to that record for as long as it lives. */
    if (index < 0 || index >= table->count) {
        G_Fatal("light record %d is outside the %d records of the level", (int)index, (int)table->count);
    }
    return Gdynlight_AllocateLightNode(intrusiveList, Scene_GetStridedWorldRecord(&g_world, index));
}

void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor) {
    CDLight *lightNode;

    lightNode = (CDLight *)(((IntrusiveList *)intrusiveList)[1].head);
#line 80
    if (lightNode != 0) {
        List_RemoveIntrusive(&((IntrusiveList *)intrusiveList)[1], lightNode);
        List_PrependIntrusive(intrusiveList, lightNode);
        lightNode->m_pROMLight = radiusDescriptor;
#line 84
        lightNode->m_bEnabled = 0;
    }
    return lightNode;
}

void Gdynlight_ReleaseLight(IntrusiveList *a, CDLight *b) {
    b->m_bEnabled = 0;
    List_RemoveIntrusive(a, b);
    List_PrependIntrusive(&a[1], b);
}

void *Gdynlight_GetFirstLight(void *intrusiveList) {
    IntrusiveList *list = intrusiveList;
    return list->head;
}

void *Gdynlight_GetNextLight(void *unused0, void *rangeNode) {
    (void)unused0;
    CDLight *node = rangeNode;
    return node->m_pNext;
}

/* ROM-grounded data: src/g_dynamicLightDirectionConstants.c */
const float g_dynamicLightDirectionConstants[2] = {
    1.0f, 0.4f,
};
