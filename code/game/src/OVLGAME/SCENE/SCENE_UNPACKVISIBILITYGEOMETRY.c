#include "PORT/GAME_AUDIO.H"
#include <math.h>
#include "COMMON/WORLD.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/SOUNDINFO.H"
#include "COMMON/OBJB.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/RESULTS.H"
#include "SYSTEM/LIST.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/GAME_SESSION.H"
#include "renderer/r_rig.h"
extern void Cache_ReleaseResource(void *cache, void *resource);
extern struct Node75 *g_regionCachedEdgePolygon;
extern struct Node75 *g_regionCachedNormalPolygon;
extern void *g_cachedCeilingCrossProductNode;
extern void *g_spawnReferenceFloorPolygon;

/* Loads a scene's light into the global light g_playerModelLighting: copies the ambient and directional colours from the scene's light settings (bytes 0xD and 0xA) into both colour copies and the direction bytes from 0x11, then scales the direction to g_lightDirectionLength_SceneUnpackvisibilitygeometry in length through Gu_Sqrtf_TurretMove and Graphu64_ScaleVector and stores it as shorts at 0x1B2B4 of the scene. */
extern u8 g_playerModelLighting[];
extern void Graphu64_ScaleVector(f32 *, f32 *, f32);
void Scene_LoadSceneLight(Shared_World *scene) {
    s32 i;
    u8 c;
    f32 v[3];
    f32 length;
    u8 *light;
    for (i = 0; i < 3; i++) {
        c = ((struct CROMLevel_t *)(scene->levelInfo))->m_AmbientLight[i];
#line 32
        light = g_playerModelLighting;
        light[i] = c;
        g_savedPlayerModelLighting[i] = c;
        c = ((struct CROMLevel_t *)(scene->levelInfo))->m_DirectionalLight[i];
#line 36
        light[i + 8] = c;
        g_savedSecondaryMenuByteOptions[i] = c;
        g_sceneLightDirection[i] = ((struct CROMLevel_t *)(scene->levelInfo))->m_Direction[i];
#line 39
    }
    v[0] = ((struct CROMLevel_t *)(scene->levelInfo))->m_Direction[0];
#line 41
    v[1] = ((struct CROMLevel_t *)(scene->levelInfo))->m_Direction[1];
#line 42
    v[2] = ((struct CROMLevel_t *)(scene->levelInfo))->m_Direction[2];
#line 43
    length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (length != 0.0f) {
        Graphu64_ScaleVector(v, v, g_lightDirectionLength / length);
        scene->lightDirection[0] = (s16)v[0];
        scene->lightDirection[1] = (s16)v[1];
        scene->lightDirection[2] = (s16)v[2];
    } else {
        /* A level with no direction must not keep the one of the level before. */
        scene->lightDirection[0] = 0;
        scene->lightDirection[1] = 0;
        scene->lightDirection[2] = 0;
    }
}
void *Playerai_GetFirstPlayer(void *);
void Scene_ReleaseCachedGeometry(void *);
void Player_ReleaseObjectHandles(void *);
/* Shut down the subsystem, free its owned resources, and unlink its list. */
void Scene_FreeSceneResources(Shared_World *sceneToFree) {
    void *firstPlayer;
    SceneLevelResources *level = &sceneToFree->resources;
    void **handles[] = {
        &level->visibilityResourceHandle, &level->levelIndexResourceHandle,
        &level->collisionResourceHandle, &level->gridBoundsResourceHandle,
        &level->sceneIndexResourceHandle, &level->levelInfoResourceHandle,
        &level->animatedInstancesResourceHandle, &level->actorLinksResourceHandle,
        &level->levelPathsResourceHandle, &level->skyLayersResourceHandle,
        &level->matrixPoolResourceHandle, &level->navPointsResourceHandle,
        &level->navLinksResourceHandle, &level->navVisionResourceHandle
    };
    unsigned i;
    R_RigClear();
    firstPlayer = Playerai_GetFirstPlayer(&g_gameSession.menu[0]);
    if (firstPlayer) Player_ReleaseObjectHandles(firstPlayer);
    G_SoundStopAll();
    G_SoundStopAll();
    for (i = 0; i < sizeof(handles) / sizeof(handles[0]); ++i) {
        if (*handles[i]) Cache_ReleaseResource(NULL, *handles[i]);
        *handles[i] = NULL;
    }
    Scene_ReleaseCachedGeometry(sceneToFree);
    /* Clear cached polygon pointers before freeing level collision geometry. */
    g_regionCachedEdgePolygon = NULL;
    g_regionCachedNormalPolygon = NULL;
    g_cachedCeilingCrossProductNode = NULL;
    g_spawnReferenceFloorPolygon = NULL;
    if (g_gameSession.players != NULL) {
        s32 cam;
        g_gameSession.players->rendering.floorPoly = NULL;
        for (cam = 0; cam < g_gameSession.players->count; cam++) {
            g_gameSession.players->actors[cam].floorPoly = NULL;
        }
    }
    /* The level section mapping goes once every node that reads it is released. */
    Cache_LevelClose((CacheSectionSet *)sceneToFree->sceneResources);
    sceneToFree->sceneResources = NULL;
    if (level->searchNodeStorage)
        Cache_FreeMemory(level->searchNodeStorage);
    level->searchNodeStorage = NULL;
}
/* Binds a loaded collision mesh to the world: records the vertex, face and edge lists from the
   node's four chunks with their counts, resets the two bucket lists and files the 48 buckets into
   the second, then for every face of both lists clears the solid bit when it is hidden and marks it
   0xF0 when its group bit is set in the current group's bitmap. */
extern s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed);
extern s32 GetPackSectionSize(s32 *table, s32 index);
static inline s32 groupHas(Shared_World *world, s32 n) {
    s32 index;
    void *g;
    u8 *bits;
    u32 mask;
    s32 size;
    index = world->level;
    g = GetPackSection(GetPackSection(GetPackSection(((void *)(world->bitSections)), 0), index), 2);
#line 120
    GetPackSection(g, 0);
    size = GetPackSectionSize(g, 1);
    bits = GetPackSection(g, 1);
    /* A group past the end of the level's bitmap is not set. */
    if (n / 8 >= size) {
        return 0;
    }
    mask = 1U << ((u32)n & 7U);
    return (s32)(bits[n / 8] & mask);
}
void Scene_UnpackVisibilityGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    Shared_World *world = (Shared_World *)argument;
    void ***handle = (void ***)loadRequest;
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
        node = ((void *)(*((void **)(*(void **)handle))));
        l0 = GetPackSection(node, 0);
        l1 = GetPackSection(node, 1);
        l2 = GetPackSection(node, 2);
        l3 = GetPackSection(node, 3);
        count = l0->second;
        ((world->recordIndex) = (&((ResidentDataChunk *)(l0))->data[0]));
#line 145
        ((world->recordArray) = ((Face *)&((ResidentDataChunk *)(l1))->data[0]));
#line 146
        world->recordCount = count;
        count = l2->second;
        ((world->alternateRecordIndex) = (&((ResidentDataChunk *)(l2))->data[0]));
#line 149
        ((world->alternateRecordArray) = ((Face *)&((ResidentDataChunk *)(l3))->data[0]));
#line 150
        world->alternateRecordCount = count;
        List_InitializeIntrusive(&world->activeLinks, offsetof(CActiveLink, prev), offsetof(CActiveLink, next));
        List_InitializeIntrusive(&world->freeLinks, offsetof(CActiveLink, prev), offsetof(CActiveLink, next));
        for (k = 0; k < 48; k++) {
            List_AppendIntrusive(&world->freeLinks, &world->linkPool[k]);
        }
        n = world->recordCount;
        for (i = 0; i < n; i++) {
            face = &((struct Face *)(world->recordArray))[i];
#line 159
            if (face->hidden != 0) {
                face->flags = (u8)(face->flags & 0xFEU);
            }
            if (groupHas(world, face->group)) {
                face->flags = (u8)(face->flags | 0xF0U);
            }
        }
        n = world->alternateRecordCount;
        for (i = 0; i < n; i++) {
            face = &((struct Face *)(world->alternateRecordArray))[i];
#line 169
            if (face->hidden != 0) {
                face->flags = (u8)(face->flags & 0xFEU);
            }
            if (groupHas(world, face->group)) {
                face->flags = (u8)(face->flags | 0xF0U);
            }
        }
    }
}
