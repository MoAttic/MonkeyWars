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
extern s32 Cache_RequestWordCountedResourcePinned(s32,void **,s32,void *);
#if __SIZEOF_POINTER__ > 4
extern void **Cache_RequestPackSection(s32,void *,s32,s32,void *,void *,void *);
extern int SetN64_GetDirectoryEntry(int *,int,int);
extern s32 SetN64_LocatePackSection(void *,s32,s32,s32 *);
#else
#line 21
extern void **Cache_RequestPackSection(s32,void *,s32,s32,void *,void *,void *);
extern int SetN64_GetDirectoryEntry(int *,int,int);
extern s32 SetN64_LocatePackSection(void *,s32,s32,s32 *);
#endif
#line 24
#undef g_cResource_UnpackRequestEntry
extern unsigned char g_cResource_UnpackRequestEntry[];
#define g_cResource_UnpackRequestEntry STORAGE_VIEW(g_cResource_UnpackRequestEntry, s32)
extern char g_sceneCollisionStorage;
void Scene_LoadSceneResources(SceneLoadResourcesView *sceneToLoad, s32 cartridgeBankKey) {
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
    s32 linkGroupTypeData;
    s32 sectionTwelveData;

    Scene_ClearSceneObjectCounts(sceneToLoad);
    sceneToLoad->reservedWord = 0;
    Scene_ResetSelectionState((char *)sceneToLoad);
    sceneToLoad->reservedWord1 = 0;
    sceneToLoad->reservedWord2 = 0;
    sceneToLoad->visibilityGroup = -1;
    sceneToLoad->reservedWord13 = 0;
    sceneToLoad->reservedWord12 = 0;
    sceneToLoad->spawnOffsetX = 0;
    sceneToLoad->spawnOffsetY = 0;
    sceneToLoad->spawnOffsetZ = 0;
    sceneToLoad->reservedWord14 = 0;
    sceneToLoad->selectedActorCount = 0;
    sceneToLoad->sceneLoadResetState = 0;
    /* The global is the holder storage; its canonical scalar declaration is incomplete. */
    ((void (*)(void *))Player_RefreshActivePlayerSceneState)(&g_playerViewRenderContext);
    /* The original resource API passes the unused arena argument. */
    Cache_DrainAndCompactResources(0);
    Cache_RequestWordCountedResourcePinned(0, (void **)&cartridgeDirectory, cartridgeBankKey, &g_cartridgeIndex);
    levelDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 5);
    sceneToLoad->levelDirectoryKey = levelDirectoryKey;
#if __SIZEOF_POINTER__ > 4
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, levelDirectoryKey, &g_sceneDirectoryResourceTag);
        GUEST_SET(sceneToLoad->levelDirectoryHandle, tmp);
    }
    textureDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 3);
    sceneToLoad->textureDirectoryKey = textureDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, textureDirectoryKey, &g_textureSetsIndex);
        GUEST_SET(sceneToLoad->textureDirectoryHandle, tmp);
    }
    sceneToLoad->objectTypes = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 2, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_objectTypesText));
    objectDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 0);
    sceneToLoad->objectDirectoryKey = objectDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, objectDirectoryKey, &g_objectsIndex);
        GUEST_SET(sceneToLoad->objectDirectoryHandle, tmp);
    }
    sceneToLoad->geometry = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 1, cartridgeBankKey, sceneToLoad, &g_sceneGeometrySectionTag, &g_sceneGeometryResourceTag));
    GUEST_SET(sceneToLoad->particleEffectHandle, Cache_RequestPackSection(0, cartridgeDirectory, 4, cartridgeBankKey, sceneToLoad, &g_sceneParticleEffectSectionTag, &g_particleEffects));
    sceneToLoad->sectionTenObjectTypes = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 10, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_objectTypesText));
    binaryDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 9);
    sceneToLoad->binaryDirectoryKey = binaryDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, binaryDirectoryKey, &g_binariesIndexText);
        GUEST_SET(sceneToLoad->binaryDirectoryHandle, tmp);
    }
    sceneToLoad->particleSwooshes = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 11, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_particleSwooshes));
    sectionTwelveData = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 12, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_sceneSectionTwelveResourceTag));
    GUEST_SET(sceneToLoad->placedActorStorage, &g_worldSnapshotNoteData);
    sceneToLoad->sectionTwelveData = sectionTwelveData;
    sceneToLoad->sectionSixAddress = SetN64_LocatePackSection(cartridgeDirectory, cartridgeBankKey, 6, &sceneToLoad->sectionSixSize);
    GUEST_SET(sceneToLoad->collisionStorage, &g_sceneCollisionStorage);
    sceneToLoad->sectionSevenAddress = SetN64_LocatePackSection(cartridgeDirectory, cartridgeBankKey, 7, &sceneToLoad->sectionSevenSize);
    warpDestinationsResource = Cache_RequestPackSection(0, cartridgeDirectory, 8, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_warpDests);
    GUEST_SET(sceneToLoad->warpDestinationsHandle, warpDestinationsResource);
    sceneToLoad->warpDestinations = GUEST_GET_WORD(*(N64cGuestPtr *)warpDestinationsResource);
    sceneToLoad->curves = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 13, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_curves));
    sceneToLoad->rumbleLabels = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 14, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_rumbleLabels));
    sceneToLoad->sectionFifteenData = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 15, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_sceneSectionFifteenResourceTag));
    sceneToLoad->graphicsetTypes = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 17, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_graphicsetType));
    graphicsetDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 16);
    sceneToLoad->graphicsetDirectoryKey = graphicsetDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, graphicsetDirectoryKey, &g_graphicsetIndex);
        GUEST_SET(sceneToLoad->graphicsetDirectoryHandle, tmp);
    }
    sectionEighteenKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 18);
    sceneToLoad->sectionEighteenKey = sectionEighteenKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, sectionEighteenKey, &g_cinemasIndexText);
        GUEST_SET(sceneToLoad->cinemaDirectoryHandle, tmp);
    }
    Menu_RequestTrackBundle();
    linkGroupTypeData = GUEST_GET_WORD(*(N64cGuestPtr *)Cache_RequestPackSection(0, cartridgeDirectory, 19, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_linkGroupTypes));
#else
#line 62
    Cache_RequestWordCountedResourcePinned(0, &sceneToLoad->levelDirectoryHandle, levelDirectoryKey, &g_sceneDirectoryResourceTag);
    textureDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 3);
    sceneToLoad->textureDirectoryKey = textureDirectoryKey;
    Cache_RequestWordCountedResourcePinned(0, &sceneToLoad->textureDirectoryHandle, textureDirectoryKey, &g_textureSetsIndex);
    sceneToLoad->objectTypes = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 2, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_objectTypesText);
    objectDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 0);
    sceneToLoad->objectDirectoryKey = objectDirectoryKey;
    Cache_RequestWordCountedResourcePinned(0, &sceneToLoad->objectDirectoryHandle, objectDirectoryKey, &g_objectsIndex);
    sceneToLoad->geometry = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 1, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_sceneGeometrySectionTag, &g_sceneGeometryResourceTag);
    sceneToLoad->particleEffectHandle = Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 4, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_sceneParticleEffectSectionTag, &g_particleEffects);
    sceneToLoad->sectionTenObjectTypes = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 10, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_objectTypesText);
    binaryDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 9);
    sceneToLoad->binaryDirectoryKey = binaryDirectoryKey;
    Cache_RequestWordCountedResourcePinned(0, &sceneToLoad->binaryDirectoryHandle, binaryDirectoryKey, &g_binariesIndexText);
    sceneToLoad->particleSwooshes = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 11, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_particleSwooshes);
    sectionTwelveData = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 12, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_sceneSectionTwelveResourceTag);
    sceneToLoad->placedActorStorage = &g_worldSnapshotNoteData;
    sceneToLoad->sectionTwelveData = sectionTwelveData;
    sceneToLoad->sectionSixAddress = SetN64_LocatePackSection(GUEST_PTR(cartridgeDirectory, void *), cartridgeBankKey, 6, &sceneToLoad->sectionSixSize);
    sceneToLoad->collisionStorage = &g_sceneCollisionStorage;
    sceneToLoad->sectionSevenAddress = SetN64_LocatePackSection(GUEST_PTR(cartridgeDirectory, void *), cartridgeBankKey, 7, &sceneToLoad->sectionSevenSize);
    warpDestinationsResource = Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 8, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_warpDests);
    sceneToLoad->warpDestinationsHandle = warpDestinationsResource;
    sceneToLoad->warpDestinations = (s32) *warpDestinationsResource;
    sceneToLoad->curves = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 13, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_curves);
    sceneToLoad->rumbleLabels = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 14, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_rumbleLabels);
    sceneToLoad->sectionFifteenData = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 15, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_sceneSectionFifteenResourceTag);
    sceneToLoad->graphicsetTypes = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 17, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_graphicsetType);
    graphicsetDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 16);
    sceneToLoad->graphicsetDirectoryKey = graphicsetDirectoryKey;
    Cache_RequestWordCountedResourcePinned(0, &sceneToLoad->graphicsetDirectoryHandle, graphicsetDirectoryKey, &g_graphicsetIndex);
    sectionEighteenKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 18);
    sceneToLoad->sectionEighteenKey = sectionEighteenKey;
    Cache_RequestWordCountedResourcePinned(0, &sceneToLoad->cinemaDirectoryHandle, sectionEighteenKey, &g_cinemasIndexText);
    Menu_RequestTrackBundle();
    linkGroupTypeData = (s32) *Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 19, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_linkGroupTypes);
#endif
#line 98
    sceneToLoad->bloodlustDirectoryKey = 0;
    sceneToLoad->bloodlustDirectorySize = 0;
    sceneToLoad->reservedWord3 = 0;
    sceneToLoad->reservedWord4 = -1;
    sceneToLoad->linkGroupTypes = linkGroupTypeData;
    if (*cartridgeDirectory >= 22) {
        sceneToLoad->bloodlustDirectoryKey = SetN64_GetDirectoryEntry(cartridgeDirectory, cartridgeBankKey, 21);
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
#if __SIZEOF_POINTER__ > 4
        bloodlustWeaponResource = Cache_RequestPackSection(0, cartridgeDirectory, 23, cartridgeBankKey, sceneToLoad, &g_cResource_UnpackRequestEntry, &g_bloodlustWeaponData);
#else
#line 115
        bloodlustWeaponResource = Cache_RequestPackSection(0, GUEST_PTR(cartridgeDirectory, void *), 23, cartridgeBankKey, GUEST_PTR(sceneToLoad, void *), &g_cResource_UnpackRequestEntry, &g_bloodlustWeaponData);
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
        Portal_LoadCollisionTable(GUEST_GET(*(N64cGuestPtr *)bloodlustWeaponResource, void *));
#else
#line 116
        Portal_LoadCollisionTable(*bloodlustWeaponResource);
#endif
#line 117
        Cache_ReleaseResource(0, bloodlustWeaponResource);
    }
    Scene_InitPreview((Shared_World *)sceneToLoad, cartridgeBankKey);
    g_screenImageResourcesEnabled = 1;
    Scene_CopySimpleModelHeader(sceneToLoad, &sceneToLoad->simpleModelHeaders[0], 3500);
    Scene_CopySimpleModelHeader(sceneToLoad, &sceneToLoad->simpleModelHeaders[1], 3501);
    Scene_CopySimpleModelHeader(sceneToLoad, &sceneToLoad->simpleModelHeaders[2], 3502);
    Scene_CopySimpleModelHeader(sceneToLoad, &sceneToLoad->simpleModelHeaders[3], 3503);
    Scene_CopySimpleModelHeader(sceneToLoad, &sceneToLoad->simpleModelHeaders[4], 3504);
    sceneToLoad->reservedWord6 = 0;
    sceneToLoad->reservedWord7 = 0;
    sceneToLoad->reservedWord9 = 0;
    sceneToLoad->reservedWord8 = 0;
    sceneToLoad->reservedWord5 = 0;
    sceneToLoad->reservedWord10 = 0;
    sceneToLoad->reservedWord11 = 0;
    Scene_LoadLevelResources(sceneToLoad, 0, 0);
}
