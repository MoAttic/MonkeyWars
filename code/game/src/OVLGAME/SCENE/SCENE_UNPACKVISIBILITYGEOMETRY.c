#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/SOUNDINFO.H"
#include "COMMON/OBJB.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/RESULTS.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "SYSTEM/LIST.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Loads a scene's light into the global light g_playerModelLighting: copies the ambient and directional colours from the scene's light settings (bytes 0xD and 0xA) into both colour copies and the direction bytes from 0x11, then scales the direction to g_lightDirectionLength_SceneUnpackvisibilitygeometry in length through Gu_Sqrtf_TurretMove and Graphu64_ScaleVector and stores it as shorts at 0x1B2B4 of the scene. */
extern u8 g_playerModelLighting[];
extern u8 g_savedPlayerModelLighting[];
extern u8 g_savedSecondaryMenuByteOptions[];
extern u8 g_sceneLightDirection[];
extern f32 Gu_Sqrtf(f32);
extern void Graphu64_ScaleVector(f32 *, f32 *, f32);
void Scene_LoadSceneLight(SceneLightLoadView *scene) {
    s32 i;
    u8 c;
    f32 v[3];
    f32 length;
    u8 *light;
    for (i = 0; i < 3; i++) {
#if __SIZEOF_POINTER__ > 4
        c = GUEST_GET(scene->light, struct CROMLevel_t *)->m_AmbientLight[i];
#else
#line 31
        c = scene->light->m_AmbientLight[i];
#endif
#line 32
        light = g_playerModelLighting;
        light[i] = c;
        g_savedPlayerModelLighting[i] = c;
#if __SIZEOF_POINTER__ > 4
        c = GUEST_GET(scene->light, struct CROMLevel_t *)->m_DirectionalLight[i];
#else
#line 35
        c = scene->light->m_DirectionalLight[i];
#endif
#line 36
        light[i + 8] = c;
        g_savedSecondaryMenuByteOptions[i] = c;
#if __SIZEOF_POINTER__ > 4
        g_sceneLightDirection[i] = GUEST_GET(scene->light, struct CROMLevel_t *)->m_Direction[i];
#else
#line 38
        g_sceneLightDirection[i] = scene->light->m_Direction[i];
#endif
#line 39
    }
#if __SIZEOF_POINTER__ > 4
    v[0] = GUEST_GET(scene->light, struct CROMLevel_t *)->m_Direction[0];
#else
#line 40
    v[0] = scene->light->m_Direction[0];
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    v[1] = GUEST_GET(scene->light, struct CROMLevel_t *)->m_Direction[1];
#else
#line 41
    v[1] = scene->light->m_Direction[1];
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    v[2] = GUEST_GET(scene->light, struct CROMLevel_t *)->m_Direction[2];
#else
#line 42
    v[2] = scene->light->m_Direction[2];
#endif
#line 43
    length = Gu_Sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (length != 0.0f) {
        Graphu64_ScaleVector(v, v, g_lightDirectionLength / length);
        scene->dir[0] = v[0];
        scene->dir[1] = v[1];
        scene->dir[2] = v[2];
    }
}
void *Playerai_GetFirstPlayer(void *);
void SoundVoicePool_StopAll(void *);
s32 * SoundVoicePool_GetGlobalState(void);
void Scene_ReleaseCachedGeometry(void *);
void Player_ReleaseObjectHandles(void *);
/* Shut down the subsystem, free its owned resources, and unlink its list. */
void Scene_FreeSceneResources(SceneResourceOwnerView *sceneToFree) {
    void *firstPlayer;
    void *firstOptionalResource;
    void *secondOptionalResource;
    void *thirdOptionalResource;
    void *nextAllocationNode;
    void *allocationBase;
    ResourceHandleLinkView *allocationNode;
    firstPlayer = Playerai_GetFirstPlayer(&g_playerViewRenderContext);
    if (firstPlayer != 0) {
        Player_ReleaseObjectHandles(firstPlayer);
    }
    SoundVoicePool_StopAll(SoundVoicePool_GetGlobalState());
    SoundElement_ClearVoiceFlags();
    SoundElement_StopAudioByMask(0x1000);
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle11, void *));
#else
#line 72
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle11);
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle1, void *));
#else
#line 73
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle1);
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle2, void *));
#else
#line 74
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle2);
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle3, void *));
#else
#line 75
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle3);
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle4, void *));
#else
#line 76
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle4);
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle5, void *));
#else
#line 77
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle5);
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle7, void *));
#else
#line 78
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle7);
#endif
#line 79
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle8, void *));
#else
#line 79
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle8);
#endif
#line 80
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle10, void *));
#else
#line 80
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle10);
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle6, void *));
#else
#line 81
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle6);
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(NULL, GUEST_GET(sceneToFree->sceneResourceHandle9, void *));
#else
#line 82
    Cache_ReleaseResource(NULL, sceneToFree->sceneResourceHandle9);
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
    firstOptionalResource = GUEST_GET(sceneToFree->firstOptionalResource, void *);
#else
#line 83
    firstOptionalResource = sceneToFree->firstOptionalResource;
#endif
#line 84
    if (firstOptionalResource != NULL) {
        Cache_ReleaseResource(NULL, firstOptionalResource);
    }
#if __SIZEOF_POINTER__ > 4
    secondOptionalResource = GUEST_GET(sceneToFree->secondOptionalResource, void *);
#else
#line 87
    secondOptionalResource = sceneToFree->secondOptionalResource;
#endif
#line 88
    if (secondOptionalResource != NULL) {
        Cache_ReleaseResource(NULL, secondOptionalResource);
    }
#if __SIZEOF_POINTER__ > 4
    thirdOptionalResource = GUEST_GET(sceneToFree->thirdOptionalResource, void *);
#else
#line 91
    thirdOptionalResource = sceneToFree->thirdOptionalResource;
#endif
#line 92
    if (thirdOptionalResource != NULL) {
        Cache_ReleaseResource(NULL, thirdOptionalResource);
    }
    Scene_ReleaseCachedGeometry(sceneToFree);
#if __SIZEOF_POINTER__ > 4
    allocationBase = GUEST_GET(sceneToFree->allocations.head, void *);
#else
#line 96
    allocationBase = sceneToFree->allocations.head;
#endif
#line 97
    allocationNode = allocationBase;
    if (allocationBase != NULL) {
        do {
#if __SIZEOF_POINTER__ > 4
            nextAllocationNode = GUEST_GET(allocationNode->resourceHandle, void *);
#else
#line 100
            nextAllocationNode = allocationNode->resourceHandle;
#endif
#line 101
            List_RemoveIntrusive(&sceneToFree->allocations, allocationNode);
            allocationNode = nextAllocationNode;
        } while (allocationNode != NULL);
    }
    Cache_FreeMemory(allocationBase);
}
/* Binds a loaded collision mesh to the world: records the vertex, face and edge lists from the
   node's four chunks with their counts, resets the two bucket lists and files the 48 buckets into
   the second, then for every face of both lists clears the solid bit when it is hidden and marks it
   0xF0 when its group bit is set in the current group's bitmap. */
extern s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed);
extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);
static inline s32 groupHas(SceneVisibilityGeometryView *world, s32 n) {
    s32 index;
    void *g;
    u8 *bits;
    s32 mask;
    index = world->group;
#if __SIZEOF_POINTER__ > 4
    g = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->tree, void *), 0), index), 2);
#else
#line 119
    g = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->tree, 0), index), 2);
#endif
#line 120
    SetN64_GetPackSection(g, 0);
    SetN64_GetPackSectionSize(g, 1);
    bits = SetN64_GetPackSection(g, 1);
    mask = 1 << (n & 7);
    return bits[n / 8] & mask;
}
void Scene_UnpackVisibilityGeometry(SceneVisibilityGeometryView *world, void ***handle) {
    void *node;
    struct IntPair *l0;
    struct IntPair *l1;
    struct IntPair *l2;
    struct IntPair *l3;
    s32 k;
    s32 i;
    s32 n;
    s32 count;
    Face *face;
    if (Ppdecom_UnpackResource(handle, 0) != 0) {
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(*GUEST_GET(*(N64cGuestPtr *)handle, N64cGuestPtr *), void *);
#else
#line 138
        node = **handle;
#endif
        l0 = SetN64_GetPackSection(node, 0);
        l1 = SetN64_GetPackSection(node, 1);
        l2 = SetN64_GetPackSection(node, 2);
        l3 = SetN64_GetPackSection(node, 3);
        count = l0->second;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(world->verts, &((ResidentDataChunk *)(l0))->data[0]);
#else
#line 144
        world->verts = &((ResidentDataChunk *)(l0))->data[0];
#endif
#line 145
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(world->faces, (Face *)&((ResidentDataChunk *)(l1))->data[0]);
#else
#line 145
        world->faces = (Face *)&((ResidentDataChunk *)(l1))->data[0];
#endif
#line 146
        world->nfaces = count;
        count = l2->second;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(world->edgeData, &((ResidentDataChunk *)(l2))->data[0]);
#else
#line 148
        world->edgeData = &((ResidentDataChunk *)(l2))->data[0];
#endif
#line 149
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(world->edges, (Face *)&((ResidentDataChunk *)(l3))->data[0]);
#else
#line 149
        world->edges = (Face *)&((ResidentDataChunk *)(l3))->data[0];
#endif
#line 150
        world->nedges = count;
        List_InitializeIntrusive(&world->listA, 0, 4);
        List_InitializeIntrusive(&world->listB, 0, 4);
        for (k = 0; k < 48; k++) {
            List_AppendIntrusive(&world->listB, &world->buckets[k]);
        }
        n = world->nfaces;
        for (i = 0; i < n; i++) {
#if __SIZEOF_POINTER__ > 4
            face = &GUEST_GET(world->faces, struct Face *)[i];
#else
#line 158
            face = &world->faces[i];
#endif
#line 159
            if (face->hidden != 0) {
                face->flags &= 0xFE;
            }
            if (groupHas(world, face->group)) {
                face->flags |= 0xF0;
            }
        }
        n = world->nedges;
        for (i = 0; i < n; i++) {
#if __SIZEOF_POINTER__ > 4
            face = &GUEST_GET(world->edges, struct Face *)[i];
#else
#line 168
            face = &world->edges[i];
#endif
#line 169
            if (face->hidden != 0) {
                face->flags &= 0xFE;
            }
            if (groupHas(world, face->group)) {
                face->flags |= 0xF0;
            }
        }
    }
}
