#include "COMMON/GAME_SESSION.H"
#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/OBJB.H"
#include "AI/NAV/PORTAL_LOADCOLLISIONTABLE.H"
#include "MENU/ITEMS/SCENE/SCENE.H"
#include "MENU/ITEMS/SCENE/SELECTION_PREVIEW_OPERATIONS.H"
#include "MENU/PAK/MENU_ISTRACKREQUESTITEM.H"

extern void Player_RefreshActivePlayerSceneState(CPlayerPool *);
extern void Cache_DrainAndCompactResources(s32 unusedHeap);
extern void *Cache_RequestWordCountedResourcePinned(s32,void **,s32,void *);
extern void **Cache_RequestPackSection(s32,void *,s32,s32,void *,void *,void *);
extern int GetDirectoryEntry(int *,int,int);
extern s32 LocatePackSection(void *,s32,s32,s32 *);
#line 24

#include "RENDER/CRESOURCE_UNPACKREQUEST.H"
#include "COMMON/WORLD.H"
#include <stddef.h>
_Static_assert(offsetof(SceneLoadResourcesView, particleEffectHandle) == offsetof(Shared_World, slotPoolDefinition), "particle definitions");
_Static_assert(offsetof(SceneLoadResourcesView, cinemaDirectoryHandle) == offsetof(Shared_World, trackBundle), "track directory");
_Static_assert(offsetof(SceneLoadResourcesView, objectTypes) == offsetof(Shared_World, modelIds), "model directory");
_Static_assert(offsetof(SceneLoadResourcesView, objectDirectoryHandle) == offsetof(Shared_World, indexedDirectory), "object directory");

extern char g_sceneCollisionStorage;
void Scene_LoadSceneResources(SceneLoadResourcesView *sceneToLoad, s32 cartridgeBankKey) {
    Shared_World *world = (Shared_World *)sceneToLoad;
    s32 *cartridgeDirectory;
    s32 *bloodlustLevelDirectory;
    void **bloodlustWeaponResource;
    void **warpDestinationsResource;
    void **bloodlustLevelResource;
    s32 levelDirectoryKey;
    s32 textureDirectoryKey;
    s32 objectDirectoryKey;
    s32 binaryDirectoryKey;
    s32 graphicsetDirectoryKey;
    s32 sectionEighteenKey;
    uintptr_t linkGroupTypeData;
    uintptr_t sectionTwelveData;

    world->resources = (SceneLevelResources){0};
    Scene_ClearSceneObjectCounts(sceneToLoad);
    sceneToLoad->reservedWord = 0;
    Scene_ResetSelectionState((char *)sceneToLoad);
    sceneToLoad->reservedWord1 = 0;
    sceneToLoad->reservedWord2 = 0;
    world->level = -1;
    world->resources.dynamicLightPool.m_ActiveList.head = 0;
    world->elapsed = 0;
    world->offset.x = 0;
    world->offset.y = 0;
    world->offset.z = 0;
    world->count = 0;
    world->specialActorCount = 0;
    world->resources.sceneLoadResetState = 0;
    Player_RefreshActivePlayerSceneState(g_gameSession.menu);
    /* The original resource API passes the unused arena argument. */
    Cache_DrainAndCompactResources(0);
    Cache_RequestWordCountedResourcePinned(0, (void **)&cartridgeDirectory, cartridgeBankKey, &g_cartridgeIndex);
    levelDirectoryKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 5);
    sceneToLoad->levelDirectoryKey = levelDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, levelDirectoryKey, &g_sceneDirectoryResourceTag);
        ((sceneToLoad->levelDirectoryHandle) = (tmp));
    }
    textureDirectoryKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 3);
    sceneToLoad->textureDirectoryKey = textureDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, textureDirectoryKey, &g_textureSetsIndex);
        ((sceneToLoad->textureDirectoryHandle) = (tmp));
    }
    sceneToLoad->objectTypes = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 2, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_objectTypesText)));
    objectDirectoryKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 0);
    sceneToLoad->objectDirectoryKey = objectDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, objectDirectoryKey, &g_objectsIndex);
        ((sceneToLoad->objectDirectoryHandle) = (tmp));
    }
    sceneToLoad->geometry = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 1, cartridgeBankKey, sceneToLoad, &Scene_ScaleDefinitionFields, &g_sceneGeometryResourceTag)));
    ((sceneToLoad->particleEffectHandle) = (Cache_RequestPackSection(0, cartridgeDirectory, 4, cartridgeBankKey, sceneToLoad, &Scene_RelocateParticleEffectData, &g_particleEffects)));
    sceneToLoad->sectionTenObjectTypes = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 10, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_objectTypesText)));
    binaryDirectoryKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 9);
    sceneToLoad->binaryDirectoryKey = binaryDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, binaryDirectoryKey, &g_binariesIndexText);
        ((sceneToLoad->binaryDirectoryHandle) = (tmp));
    }
    sceneToLoad->particleSwooshes = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 11, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_particleSwooshes)));
    sectionTwelveData = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 12, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_sceneSectionTwelveResourceTag)));
    ((sceneToLoad->placedActorStorage) = (&g_worldSnapshotNoteData));
    sceneToLoad->sectionTwelveData = sectionTwelveData;
    sceneToLoad->sectionSixAddress = LocatePackSection(cartridgeDirectory, cartridgeBankKey, 6, &sceneToLoad->sectionSixSize);
    ((sceneToLoad->collisionStorage) = (&g_sceneCollisionStorage));
    sceneToLoad->sectionSevenAddress = LocatePackSection(cartridgeDirectory, cartridgeBankKey, 7, &sceneToLoad->sectionSevenSize);
    warpDestinationsResource = Cache_RequestPackSection(0, cartridgeDirectory, 8, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_warpDests);
    ((sceneToLoad->warpDestinationsHandle) = (warpDestinationsResource));
    sceneToLoad->warpDestinations = ((uintptr_t)(*(void **)warpDestinationsResource));
    sceneToLoad->curves = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 13, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_curves)));
    sceneToLoad->rumbleLabels = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 14, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_rumbleLabels)));
    sceneToLoad->sectionFifteenData = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 15, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_sceneSectionFifteenResourceTag)));
    sceneToLoad->graphicsetTypes = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 17, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_graphicsetType)));
    graphicsetDirectoryKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 16);
    sceneToLoad->graphicsetDirectoryKey = graphicsetDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, graphicsetDirectoryKey, &g_graphicsetIndex);
        ((sceneToLoad->graphicsetDirectoryHandle) = (tmp));
    }
    sectionEighteenKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 18);
    sceneToLoad->sectionEighteenKey = sectionEighteenKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, sectionEighteenKey, &g_cinemasIndexText);
        ((sceneToLoad->cinemaDirectoryHandle) = (tmp));
    }
    Menu_RequestTrackBundle();
    linkGroupTypeData = ((uintptr_t)(*(void **)Cache_RequestPackSection(0, cartridgeDirectory, 19, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_linkGroupTypes)));
#line 98
    sceneToLoad->bloodlustDirectoryKey = 0;
    sceneToLoad->bloodlustDirectorySize = 0;
    sceneToLoad->reservedWord3 = 0;
    sceneToLoad->reservedWord4 = -1;
    sceneToLoad->linkGroupTypes = linkGroupTypeData;
    if (*cartridgeDirectory >= 22) {
        sceneToLoad->bloodlustDirectoryKey = GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 21);
        bloodlustLevelResource = /* This callee returns its allocated resource handle, not an integer ID. */
            ((void **(*)(s32,void **,s32,void *,s32))Cache_RequestWordCountedResource)(0, (void **)&bloodlustLevelDirectory, sceneToLoad->bloodlustDirectoryKey, &g_constructBlLevelDataIndex, 1);
        if (bloodlustLevelResource != 0) {
            sceneToLoad->bloodlustDirectorySize = (s32) (((*bloodlustLevelDirectory * 4) + 15) & ~7);
            Cache_ReleaseResource(0, bloodlustLevelResource);
        } else {
            sceneToLoad->bloodlustDirectoryKey = 0;
        }
    }
    if (*cartridgeDirectory >= 24) {
        bloodlustWeaponResource = Cache_RequestPackSection(0, cartridgeDirectory, 23, cartridgeBankKey, sceneToLoad, &CResource_UnpackRequest, &g_bloodlustWeaponData);
#line 116
        Portal_LoadCollisionTable(((void *)(*(void **)bloodlustWeaponResource)));
#line 117
        Cache_ReleaseResource(0, bloodlustWeaponResource);
    }
    Scene_InitPreview((Shared_World *)sceneToLoad, cartridgeBankKey);
    g_screenImageResourcesEnabled = 1;
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[0], 3500);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[1], 3501);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[2], 3502);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[3], 3503);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[4], 3504);
    sceneToLoad->reservedWord5 = 0;
    Scene_LoadLevelResources(sceneToLoad, 0, 0);
}
