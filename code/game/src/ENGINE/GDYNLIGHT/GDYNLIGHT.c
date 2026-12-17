#include "RENDER/RANGENODE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "include_asm.h"

extern void Graphu64_ScaleVector(void *, void *, f32);

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

extern void *Scene_GetStridedWorldRecord(struct Shared_World *object, int index);

void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor);

void Gdynlight_AccumulateLightDirections(RangeNode **lightList, CVector3 position,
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
    RangeNode *node;
    u16 *radius_ptr;

    node = GUEST_GET(*(GUEST_PTR_FIELD(RangeNode *) *)lightList, RangeNode *);
    if (node != 0) {
        do {
            if (node->active != 0) {
                absoluteDeltaX = position.x - (f32)node->x;
                radius_ptr = GUEST_GET(node->radius, u16 *);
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
                    Graphu64_NormalizeVec3(&delta);
                    directionWeight = falloffFraction * g_dynamicLightDirectionScale;
                    Graphu64_ScaleVector(&delta, &delta, directionWeight);
                    Graphu64_AddVec3(left, left, &delta);
                    *remainingIntensity -= directionWeight;
                }
            }
            node = GUEST_GET(node->next, RangeNode *);
        } while (node != 0);
    }
}

void *Gdynlight_AllocateWorldLight(void *intrusiveList, s32 index) {
    return Gdynlight_AllocateLightNode(intrusiveList, Scene_GetStridedWorldRecord(&g_world, index));
}

void *Gdynlight_AllocateLightNode(void *intrusiveList, void *radiusDescriptor) {
    void *lightNode;

#if __SIZEOF_POINTER__ > 4
    lightNode = GUEST_GET(((IntrusiveList *)intrusiveList)[1].head, void *);
#else
#line 79
    lightNode = ((IntrusiveList *)intrusiveList)[1].head;
#endif
#line 80
    if (lightNode != 0) {
        List_RemoveIntrusive(&((IntrusiveList *)intrusiveList)[1], lightNode);
        List_PrependIntrusive(intrusiveList, lightNode);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((RangeNode *)lightNode)->radius, radiusDescriptor);
#else
#line 83
        ((RangeNode *)lightNode)->radius = radiusDescriptor;
#endif
#line 84
        ((RangeNode *)lightNode)->active = 0;
    }
    return lightNode;
}

void Gdynlight_ReleaseLight(IntrusiveList *a, RangeNode *b) {
    b->active = 0;
    List_RemoveIntrusive(a, b);
    List_PrependIntrusive(&a[1], b);
}

int Gdynlight_GetFirstLight(void *intrusiveList) {
    IntrusiveList *list = intrusiveList;
#if __SIZEOF_POINTER__ > 4
    return ((int)GUEST_GET_WORD(list->head));
#else
#line 97
    return (int)list->head;
#endif
#line 98
}

int Gdynlight_GetNextLight(void *unused0, void *rangeNode) {
    RangeNode *node = rangeNode;
#if __SIZEOF_POINTER__ > 4
    return ((int)GUEST_GET_WORD(node->next));
#else
#line 102
    return (int)node->next;
#endif
#line 103
}

/* ROM-grounded data: src/g_dynamicLightDirectionConstants.c */
const float g_dynamicLightDirectionConstants[2] = {
    1.0f, 0.4f,
};
