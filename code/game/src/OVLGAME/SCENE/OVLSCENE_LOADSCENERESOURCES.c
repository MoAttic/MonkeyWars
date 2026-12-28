#include "COMMON/GAME_SESSION.H"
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
#include "SCENE/LEVEL_SECTIONS.H"
#include "PORT/GAME_FAIL.H"

extern void Player_RefreshActivePlayerSceneState(CPlayerPool *);
extern void Cache_DrainAndCompactResources(s32 unusedHeap);
extern void *Cache_RequestWordCountedResourcePinned(s32,void **,s32,void *);
#line 24

#include "RENDER/CRESOURCE_UNPACKREQUEST.H"
#include "COMMON/WORLD.H"
#include <stddef.h>

/* Root world section numbers of the pack schema (data/world/<name>.bin). */
enum {
    ROOT_OBJECTS_INDEX = 0,
    ROOT_SCENE_GEOMETRY = 1,
    ROOT_OBJECT_TYPES = 2,
    ROOT_TEXTURES_INDEX = 3,
    ROOT_PARTICLE_EFFECTS = 4,
    ROOT_LEVELS_INDEX = 5,
    ROOT_SECTION_SIX = 6,
    ROOT_SECTION_SEVEN = 7,
    ROOT_WARP_DESTS = 8,
    ROOT_BINARIES_INDEX = 9,
    ROOT_OBJECT_TYPES_EXTRA = 10,
    ROOT_PARTICLE_SWOOSHES = 11,
    ROOT_SECTION_TWELVE = 12,
    ROOT_CURVES = 13,
    ROOT_RUMBLE_LABELS = 14,
    ROOT_SECTION_FIFTEEN = 15,
    ROOT_SPRITES_INDEX = 16,
    ROOT_GRAPHICSET_TYPES = 17,
    ROOT_CINEMAS_INDEX = 18,
    ROOT_LINK_GROUP_TYPES = 19,
    ROOT_BLOODLUST_LEVELS_INDEX = 21,
    ROOT_BLOODLUST_WEAPON_DATA = 23
};

extern char g_sceneCollisionStorage;

/**
 * Stops the game unless a root pack table lies inside its section: the section count, that many offsets and the total
 * size, none of them backwards or past the section.
 * @param table Start of the section.
 * @param size Size of the section in bytes.
 * @param section Root section number.
 */
static void checkRootTable(const void *table, s32 size, s32 section) {
    const u32 *words = table;
    u32 previous = 0;
    u32 i;

    if (words == NULL || size < 8 || words[0] > (u32)size / 4 - 2) {
        G_Fatal("root world section %d of %d bytes is not a pack table", section, size);
    }
    for (i = 0; i <= words[0]; i++) {
        if (words[1 + i] < previous || words[1 + i] > (u32)size) {
            G_Fatal("root world section %d of %d bytes is cut off", section, size);
        }
        previous = words[1 + i];
    }
}

/**
 * Takes the root tables with a row for each pack arena again after a live refresh added arenas. It runs between levels,
 * with the old level freed, and does nothing when no arena was added.
 * @param world The scene, loaded by Scene_LoadSceneResources.
 */
void Scene_RefreshPackTables(Shared_World *world) {
    if (!Cache_RefreshRootSections()) {
        return;
    }
    const CacheSectionSet *root = Cache_RootSections();
    const s32 levelDirectoryKey = Cache_SectionKey(root, ROOT_LEVELS_INDEX);
    void *directory;
    world->resourceBank = levelDirectoryKey;
    Cache_RequestWordCountedResourcePinned(0, &directory, levelDirectoryKey, &g_sceneDirectoryResourceTag);
    world->resourceDirectory = directory;
    world->actorDefinitions = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_SCENE_GEOMETRY, world, &Scene_ScaleDefinitionFields, &g_sceneGeometryResourceTag)));
    world->noteCount = Cache_SectionSize(root, ROOT_SECTION_SIX);
    checkRootTable(root->root_data[ROOT_SECTION_SIX], world->noteCount, ROOT_SECTION_SIX);
    checkRootTable(root->root_data[ROOT_SECTION_SEVEN], Cache_SectionSize(root, ROOT_SECTION_SEVEN), ROOT_SECTION_SEVEN);
    world->bitSections = root->root_data[ROOT_SECTION_SIX];
    world->secondaryLevels = root->root_data[ROOT_SECTION_SEVEN];
    void **warps = Cache_RequestSection(root, ROOT_WARP_DESTS, world, &CResource_UnpackRequest, &g_warpDests);
    checkRootTable(*warps, Cache_SectionSize(root, ROOT_WARP_DESTS), ROOT_WARP_DESTS);
    world->placedObjectTable = ((uintptr_t)(*warps));
}

/**
 * Loads the root world sections a scene reads for every level.
 * The sections come from data/world in the pack through the section layer, which Scene_LevelsBind wired at startup.
 * @param sceneToLoad The scene whose resource handles and keys are filled.
 * @param cartridgeBankKey Resource address of the root world data, handed on to the preview setup.
 */
void Scene_LoadSceneResources(Shared_World *sceneToLoad, s32 cartridgeBankKey) {
    Shared_World *world = sceneToLoad;
    const CacheSectionSet *root = Cache_RootSections();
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
    world->mode = 0;
    Scene_ResetSelectionState((char *)sceneToLoad);
    world->level = -1;
    world->resources.dynamicLightPool.m_ActiveList.head = 0;
    world->eventPhase = 0;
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
    levelDirectoryKey = Cache_SectionKey(root, ROOT_LEVELS_INDEX);
    world->resourceBank = levelDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, levelDirectoryKey, &g_sceneDirectoryResourceTag);
        ((world->resourceDirectory) = (tmp));
    }
    textureDirectoryKey = Cache_SectionKey(root, ROOT_TEXTURES_INDEX);
    world->textureBank = textureDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, textureDirectoryKey, &g_textureSetsIndex);
        ((world->textureDirectory) = (tmp));
    }
    world->modelIds = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_OBJECT_TYPES, sceneToLoad, &CResource_UnpackRequest, &g_objectTypesText)));
    objectDirectoryKey = Cache_SectionKey(root, ROOT_OBJECTS_INDEX);
    world->indexedBank = objectDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, objectDirectoryKey, &g_objectsIndex);
        ((world->indexedDirectory) = (tmp));
    }
    world->actorDefinitions = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_SCENE_GEOMETRY, sceneToLoad, &Scene_ScaleDefinitionFields, &g_sceneGeometryResourceTag)));
    ((world->slotPoolDefinition) = ((void *)Cache_RequestSection(root, ROOT_PARTICLE_EFFECTS, sceneToLoad, &Scene_RelocateParticleEffectData, &g_particleEffects)));
    world->lookupTable = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_OBJECT_TYPES_EXTRA, sceneToLoad, &CResource_UnpackRequest, &g_objectTypesText)));
    binaryDirectoryKey = Cache_SectionKey(root, ROOT_BINARIES_INDEX);
    world->lookupBank = binaryDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, binaryDirectoryKey, &g_binariesIndexText);
        ((world->lookupDirectory) = (tmp));
    }
    world->objectSections = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_PARTICLE_SWOOSHES, sceneToLoad, &CResource_UnpackRequest, &g_particleSwooshes)));
    sectionTwelveData = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_SECTION_TWELVE, sceneToLoad, &CResource_UnpackRequest, &g_sceneSectionTwelveResourceTag)));
    world->records = sectionTwelveData;
    world->noteCount = Cache_SectionSize(root, ROOT_SECTION_SIX);
    /* Root sections six and seven are pack tables the scene reads in place: the level bit sets and the secondary levels. */
    checkRootTable(root->root_data[ROOT_SECTION_SIX], world->noteCount, ROOT_SECTION_SIX);
    checkRootTable(root->root_data[ROOT_SECTION_SEVEN], Cache_SectionSize(root, ROOT_SECTION_SEVEN), ROOT_SECTION_SEVEN);
    world->bitSections = root->root_data[ROOT_SECTION_SIX];
    world->secondaryLevels = root->root_data[ROOT_SECTION_SEVEN];
    warpDestinationsResource = Cache_RequestSection(root, ROOT_WARP_DESTS, sceneToLoad, &CResource_UnpackRequest, &g_warpDests);
    checkRootTable(*(void **)warpDestinationsResource, Cache_SectionSize(root, ROOT_WARP_DESTS), ROOT_WARP_DESTS);
    world->placedObjectTable = ((uintptr_t)(*(void **)warpDestinationsResource));
    world->stridedRecords = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_CURVES, sceneToLoad, &CResource_UnpackRequest, &g_curves)));
    world->rumbleLabels = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_RUMBLE_LABELS, sceneToLoad, &CResource_UnpackRequest, &g_rumbleLabels)));
    world->sectionFifteenData = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_SECTION_FIFTEEN, sceneToLoad, &CResource_UnpackRequest, &g_sceneSectionFifteenResourceTag)));
    world->resourceKindTable = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_GRAPHICSET_TYPES, sceneToLoad, &CResource_UnpackRequest, &g_graphicsetType)));
    graphicsetDirectoryKey = Cache_SectionKey(root, ROOT_SPRITES_INDEX);
    world->resourceKindBank = graphicsetDirectoryKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, graphicsetDirectoryKey, &g_graphicsetIndex);
        ((world->resourceKindDirectory) = (tmp));
    }
    sectionEighteenKey = Cache_SectionKey(root, ROOT_CINEMAS_INDEX);
    world->trackLookup = sectionEighteenKey;
    {
        void *tmp;
        Cache_RequestWordCountedResourcePinned(0, &tmp, sectionEighteenKey, &g_cinemasIndexText);
        ((world->trackBundle) = (tmp));
    }
    Menu_RequestTrackBundle();
    linkGroupTypeData = ((uintptr_t)(*(void **)Cache_RequestSection(root, ROOT_LINK_GROUP_TYPES, sceneToLoad, &CResource_UnpackRequest, &g_linkGroupTypes)));
#line 98
    world->resourceHandle = 0;
    world->resourceKey = -1;
    world->actorRecords = linkGroupTypeData;
    world->challengeFile = Cache_SectionKey(root, ROOT_BLOODLUST_LEVELS_INDEX);
    bloodlustLevelResource = /* This callee returns its allocated resource handle, not an integer ID. */
        ((void **(*)(s32,void **,s32,void *,s32))Cache_RequestWordCountedResource)(0, (void **)&bloodlustLevelDirectory, world->challengeFile, &g_constructBlLevelDataIndex, 1);
    if (bloodlustLevelResource == 0) {
        G_Fatal("the bloodlust level directory at %#x did not load", (unsigned)world->challengeFile);
    }
    world->challengeFileSize = (s32)((((u32)*bloodlustLevelDirectory * 4U) + 15U) & ~7U);
    Cache_ReleaseResource(0, (void *)bloodlustLevelResource);
    bloodlustWeaponResource = Cache_RequestSection(root, ROOT_BLOODLUST_WEAPON_DATA, sceneToLoad, &CResource_UnpackRequest, &g_bloodlustWeaponData);
    Portal_LoadCollisionTable(((void *)(*(void **)bloodlustWeaponResource)));
    Cache_ReleaseResource(0, (void *)bloodlustWeaponResource);
    Scene_InitPreview((Shared_World *)sceneToLoad, cartridgeBankKey);
    g_screenImageResourcesEnabled = 1;
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[0], 3500);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[1], 3501);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[2], 3502);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[3], 3503);
    Scene_CopySimpleModelHeader(sceneToLoad, &world->resources.simpleModelHeaders[4], 3504);
    Scene_LoadLevelResources(sceneToLoad, 0, 0);
}
