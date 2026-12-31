#include <stdio.h>
#include <string.h>
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAME_SESSION.H"
#include "SCENE/SCENE_LOADLEVELRESOURCES.H"
#include "ENGINE/SCENE_LOADLEVELRESOURCES.H"
extern void Scene_SampleVolumeLighting(void *, int, void *, void *);
#include "COMMON/NAVIGATION_GRAPH.H"
#include <stddef.h>
extern CNavData g_navigationGraph;
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/LONE/g_currentStagePreset.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "TYPES.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/LEVEL.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "PORT/CHICKEN.H"
#include "PORT/FIGHTER_SEAT.H"
#include "assets/pack_additive.h"
#include "qcommon/com_format.h"
#include "SCENE/LEVEL_LOADS.H"
#include "SCENE/SCENEFONTRESOURCES.H"
#include "SCENE/SCENEACTORRESOURCES.H"
#include "SCENE/SCENERESOURCES.H"
#include "SCENE/SCENEPRIMARYACTORS.H"
#include "SCENE/SCENEACTORKIND.H"
#include "SCENE/SCENEACTORTABLES.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "SCENE/SHARED_S2.H"
#include "SCENE/SHAREDRECAT91.H"
#include "SCENE/SHAREDRECAT94.H"
#include "SCENE/SHARED_S6.H"
#include "SCENE/SHAREDRECAT14.H"
#include "SCENE/SHAREDRECAT28V1.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/S1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "AI/NAV/PORTAL_LINKNAVIGATIONOBJECTS.H"
#include "AI/NAV/PORTAL_INITSEARCHNODE.H"
#include "OVLGAME/SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS.H"
#include "SCHED/COLLIDE.H"
#include "OVLGAME/OVLGAME_INITIALIZEDYNAMICLIGHTPOOL.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "include_asm.h"
#include "SCENE/SIMPLE_INSTANCE_RECORD.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/OBJB.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "PORT/GAME_FAIL.H"
#include "SCENE/LEVEL_LIGHT.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "assets/pack_overlay.h"
#include "level/level_build.h"
#include "renderer/r_level_light.h"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/OBJRECAT5F14.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/SHOWCASE.H"
#include "SCENE/MATCH_TEXTURES.H"

/* 80286050_2.CPP */
/* Collects up to sixteen switch objects (descriptor type 0xD) of a world into its switch list, first syncing each one's flag 4 with the switch table g_currentStagePreset when its kind is 0xD34 to 0xD37: model 0xD2B follows table byte 1, models 0xD2C to 0xD2E follow their own table byte, and any other model clears the flag; the flag is set when the byte is zero. */

void Scene_CollectLevelSwitches(Shared_World *world) {
    LevelActor *object;
    SceneSwitchDescriptor *descriptor;
    s32 found;
    s32 i;

    found = 0;
    object = ((LevelActor *)(world->actors));
#line 81
    world->count = 0;
    for (i = 15; i >= 0; i--) {
        ((world->objects[i]) = (void *)(0));
#line 84
    }
    for (i = 0; i < world->actorCount; object++, i++) {
        descriptor = ((SceneSwitchDescriptor *)(object->definition));
#line 87
        if (descriptor->type == 13) {
            if (((u8 *)(g_currentStagePreset)) != 0 && (unsigned)(descriptor->kind - 3380) < 4) {
                switch (descriptor->model) {
                case 3371:
                    if (((u8 *)(g_currentStagePreset))[1] == 0) {
                        descriptor->flags = (__typeof__(descriptor->flags))((u32)descriptor->flags | 4U);
                    } else {
                        descriptor->flags = (__typeof__(descriptor->flags))((u32)descriptor->flags & ~4U);
                    }
                    break;
                case 3372:
                case 3373:
                case 3374:
                    if (((u8 *)(g_currentStagePreset))[((struct SceneSwitchDescriptor *)(object->definition))->model - 3370] == 0) {
#line 101
                        ((struct SceneSwitchDescriptor *)(object->definition))->flags = (__typeof__(((struct SceneSwitchDescriptor *)0)->flags))((u32)((struct SceneSwitchDescriptor *)(object->definition))->flags | 4U);
#line 102
                        break;
                    }
                    [[fallthrough]];
                default:
                    ((struct SceneSwitchDescriptor *)(object->definition))->flags = (__typeof__(((struct SceneSwitchDescriptor *)0)->flags))((u32)((struct SceneSwitchDescriptor *)(object->definition))->flags & ~4U);
#line 106
                    break;
                }
            }
            ((world->objects[found]) = (object));
#line 110
            found++;
        }
        if (found >= 16) {
            break;
        }
    }
    world->count = found;
}

/* Hands the renderer the light rig of the level: the pack's or the built in overlay. A level that is no arena has none.
 * A bad overlay stops the run. */
static void Scene_LoadLevelRig(uint32_t id) {
    R_Rig rig;
    const int status = Pack_OverlayLoad(Scene_LevelsVfs(), id, &rig);
    if (status == MOTECH_OK) {
        Level_MirrorRig(id, &rig);
        R_RigSet(&rig);
    } else if (status == MOTECH_ERR_NOT_FOUND) {
        R_RigClear();
    } else {
        G_Fatal("the lighting overlay of level %u is not valid, status %d", (unsigned)id, status);
    }
}

/* SCENE.CPP */
/* Unknown data types are explicit unresolved contracts, never guessed s32. */

extern void Nav_ResetPlayerState(s32 *state);
extern void Scene_RefreshPackTables(Shared_World *world);
extern void Portal_AssignPlatformEndpoints(CNavData *graph);
extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *point);
extern void * Playerai_GetPlayerByIndex(void *world, u32 playerIndex);
extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);
extern void Gobjinst_UpdateActorRootDisplacement(void *, f32);
extern void Gobjinst_DispatchActorTypeUpdate(void *);
extern f32 Gobjinst_UpdateActorController(void *, f32);
extern struct CacheResourceBlockView * Cache_AllocateResource(s32 unusedCache, s32 byteCount, u32 allocationFlags, const void *context);
extern void Cache_DrainAndCompactResources(s32);
extern void *Cache_RequestWordCountedResourcePinned(s32, void *, s32, const void *);
extern void **Cache_RequestPackSection(s32 cacheAddress, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, const void *loadTag);
#include "SCENE/LEVEL_SECTIONS.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"

/* Level section numbers of the pack schema (levels/NNNN/<name>.bin). */
enum {
    LEVEL_SECTION_INFO = 0,
    LEVEL_SECTION_COLLISION = 1,
    LEVEL_SECTION_LEVEL_PATHS = 2,
    LEVEL_SECTION_ANIMATED_INSTANCES = 3,
    LEVEL_SECTION_GRID_BOUNDS = 4,
    LEVEL_SECTION_SCENE_INDEX = 5,
    LEVEL_SECTION_SKY_LAYERS = 6,
    LEVEL_SECTION_ACTOR_LINKS = 7,
    LEVEL_SECTION_NAV_POINTS = 9,
    LEVEL_SECTION_NAV_LINKS = 10,
    LEVEL_SECTION_NAV_VISION = 11,
    LEVEL_SECTION_VISIBILITY = 12
};
extern void Cache_WaitForResourceLoads(void);
extern void Scene_ShowResultsGoal(void);
extern s32 Scene_GetModelIdAtIndex(void *world, int modelIndex);
extern void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes);
extern void Scene_ClearSceneObjectCounts(void *object);
extern void Scene_UnlockActiveSectionResources(void *owner);
extern void Scene_ResetTransitionViewport(void);
extern void Scene_ReleaseCachedLevelData(Shared_World *world);
extern int GetDirectoryEntry(int *directory, int bankOffset, int level);
extern s32 OnScreen_StartFirstStatusBar(void *widget, void *owner, void *target);
extern void OnScreen_StartSecondStatusBar(void *hud, void *owner, void *target);
extern void Menu_TriggerTrackEvent(int event);
extern void Player_RefreshActivePlayerSceneState(CPlayerPool *pool);
extern void Pools_InitGroupPools(struct ScreenMessageOwner *group);
extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *animationPool);
struct EntryBlock;
struct EffectSystem;
struct RibbonWorld;
extern char g_actorParticleScene;
extern void Batch_InitEntryBatch(struct EntryBlock *batch, s32 *entries, s32 count);
extern void Batch_InitSlotPool(struct EffectSystem *pool, void *resource);
extern void Scene_LoadSceneLight(Shared_World *scene);
extern void Scene_FreeSceneResources(Shared_World *sceneToFree);
extern void Scene_UpdatePendingObjects(Shared_World *pendingWorld);
extern void Scene_DispatchSelectedEntityKinds(Shared_World *world);
extern void Effect_InitEffectPool(EffectSlotPool *world);
extern void Hud_InitializeWorldActorPools(struct RibbonWorld *world);
extern void Hud_StartPanelMovers(void *panel);

extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void Scene_UnpackVisibilityGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void Scene_BuildCollisionGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void Scene_BuildPlacedActors(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void Scene_ResolveFrameItemReferences(uintptr_t argument, struct ResourceLoadRequest *loadRequest);


extern unsigned char s_matricesText[];                          /* unable to generate initializer: unknown type; const */

                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_collisionText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char g_gridBoundsAndSectionsIndexText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char g_sceneIndexResourceTag[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_visibilityText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char g_visibilityHeaderResourceTag[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_linksText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_levelPathsText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_levelInfoText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char g_levelNavigationResourceNames[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char g_navigationLinksResourceName[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_levelNavVisionText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_skyLayersText[];                          /* unable to generate initializer: unknown type; const */
extern unsigned char s_animatedInstancesText[];                          /* unable to generate initializer: unknown type; const */
extern s32 g_gameLoopFrameCount;                          /* const */

       /* const */

/* const */

#include "PORT/FIGHTER_FALLEN.H"

/* A level flies its camera before a match, not before a demo, unless g_introLoop asks a demo for it too. */
static void show_level_intro(Shared_World *world, s32 allowTransition) {
    const bool idle = (Cinema_IsSequenceActive() == 0) && (allowTransition != 0) && (world->selectionFlags != 0);
    if (!idle) {
        return;
    }
    if (g_gameSettings.counters.transitionActive != 0 && !G_ShowcaseIntroAsked()) {
        return;
    }
    Scene_ResetTransitionViewport();
    const s32 previousStageId = (world->selectionValues[0]);
    if ((u32) (previousStageId - 3010) < 351U) {
        Menu_TriggerTrackEvent(((previousStageId - 3010) / 10) + 601);
    }
    Scene_ShowResultsGoal();
}

static void release_previous_level(Shared_World *world) {
    Scene_UnlockActiveSectionResources(world);
    (world->mode) = 0;
    Cache_WaitForResourceLoads();
    Fighter_LevelLeft();
    Scene_ReleaseCachedLevelData(world);
    Cache_DrainAndCompactResources(0);
    if ((world->level) != -1) {
        Scene_FreeSceneResources(world);
    }
    /* A live refresh may have added pack arenas, whose rows the root tables lack until now. */
    Scene_RefreshPackTables(world);
    (((g_navigationGraph.points)) = (void *)(0));
    (((g_navigationGraph.m_pusNavLinks)) = (void *)(0));
    (((g_navigationGraph.links)) = (void *)(0));
    (g_navigationGraph.m_nNavNodes) = 0;
    (g_navigationGraph.m_nNavLinks) = 0;
    (g_navigationGraph.visionCount) = 0;
    Cache_DrainAndCompactResources(0);
}

static void reset_scene_pools(Shared_World *world) {
    g_gameLoopFrameCount = 0;
    Cache_SetResourceActivityState(8);
    Scene_ClearSceneObjectCounts(world);
    Batch_InitSlotPool(&world->batchSlotPool, *(void **)(world->slotPoolDefinition));
    Effect_InitEffectPool(&world->system11778);
    Ovlgame_InitializeSceneEffectPool(&world->effectPool[0]);
    Hud_InitializeWorldActorPools((struct RibbonWorld *)(void *)&g_actorParticleScene);
    CCollision_Initialize();
    Ovlgame_InitializeDynamicLightPool(&world->resources.dynamicLightPool);
    Hud_StartPanelMovers(&g_gameSession.hud);
}

void Scene_StartStatusBar(SharedPlayer *player) {
    /* The gauges keep their words, since a live refresh of the packs takes the title of a pack character away. */
    static char names[2][sizeof ((Pack_Character *)nullptr)->title];
    const u8 statusBarKind = player->record->controlMode;
    if (statusBarKind == 0) {
        return;
    }
    if (statusBarKind == 1) {
        Com_Text(names[0], sizeof names[0], "%s", Fighter_Label(player->record));
        OnScreen_StartFirstStatusBar(&g_gameSession.hud, player, names[0]);
    } else if (statusBarKind == 2) {
        Com_Text(names[1], sizeof names[1], "%s", Fighter_Label(player->record));
        OnScreen_StartSecondStatusBar(&g_gameSession.hud, player, names[1]);
    }
    if (player->record->character == 11) {
        OnScreen_StartFirstStatusBar(&g_gameSession.hud, player, g_firstStatusBarTarget);
    }
}

static void start_players(void) {
    for (s32 i = 0; i < 8; i++) {
        SharedPlayer *player = Playerai_GetPlayerByIndex(g_gameSession.menu, (u32)i);
        if (player == 0) {
            continue;
        }
        if ((player->record->enabled == 1) && (player->record->locked == 1)) {
            Nav_ResetPlayerState(((s32 *)(player->aiController)));
        }
        if (g_matchRoundCounters.enabled != 0) {
            Scene_StartStatusBar(player);
        }
    }
}

/* The stages whose level shows the visibility grid. */
static bool shows_visibility(s32 stage) {
    switch (stage) {
    case 4666:
    case 7100:
    case 7200:
    case 7300:
    case 7400:
    case 7401:
    case 7500:
    case 7501:
    case 7601:
    case 7602:
        return true;
    default:
        return false;
    }
}

/* The matrices the pool of a stage holds: the large stages are those that show the grid, one of them smaller. */
static s32 matrix_pool_size(s32 stage) {
    s32 count = 800;
    if (stage == 7601) {
        count = 1200;
    } else if (shows_visibility(stage)) {
        count = 3200;
    }
    if (g_gameSettings.local != 0) {
        count += 512;
    }
    return count;
}

/* Sets the level in force. A level past the directory takes the last one, without its intro. */
static s32 select_level(Shared_World *world, s32 target, s32 allowTransition) {
    s32 levelSelection = target;
    const s32 levelCount = *((s32 *)((world->resourceDirectory)));
    if (levelCount < levelSelection) {
        levelSelection = levelCount - 1;
        allowTransition = 0;
    }
    (world->level) = levelSelection;
    if (allowTransition == 0) {
        (world->selectionFlags) = 0;
    }
    Scene_CopyLevelName(world, levelSelection, &world->resources.levelNameBuffer, 63);
    (world->visibilityEnabled) = shows_visibility(world->selectionValues[0]);
    return levelSelection;
}

static void load_visibility_sections(Shared_World *world, CacheSectionSet *levelSet) {
    const s32 visibilityResourceKey = Cache_SectionKey(levelSet, LEVEL_SECTION_VISIBILITY);
    void *tmp;

    (world->visibilityResourceKey) = visibilityResourceKey;
    (world->resources.visibilityResourceHandle) = Cache_RequestWordCountedResourcePinned(0, (void *)&tmp, visibilityResourceKey, &s_visibilityText);
    ((world->resources.visibilityTable) = (tmp));
    void **handle = Cache_RequestPackSection(0, (((void *)(world->resources.visibilityTable))), 0, (world->visibilityResourceKey), world, 0, &g_visibilityHeaderResourceTag);
    *(struct SceneResourceSixWordRecord *)&world->resources.visibilityHeader[0] = *((struct SceneResourceSixWordRecord *)(*(void **)handle));
    Cache_ReleaseResource(0, (void *)handle);
    (world->resources.hasVisibilityPayload) = (world->resources.visibilityHeader[4]) != 0 || (world->resources.visibilityHeader[5]) != 0;
}

/* Opens the level of the pack and requests its geometry, its visibility and its texts. */
static CacheSectionSet *open_level(Shared_World *world, s32 levelSelection) {
    const s32 count = matrix_pool_size(world->selectionValues[0]);
    Cache_DrainAndCompactResources(0);
    struct CacheResourceBlockView *matrices = Cache_AllocateResource(0, count * 64, 3, &s_matricesText);
    (((world->resources.matrixPoolResourceHandle)) = ((void *)matrices));
    Batch_InitEntryBatch(&world->matrixPool, matrices->data, count);
    /* The level opens through Pack_LevelOpen on Sys_Jobs. Its sections are mapped and closed with the scene. */
    CacheSectionSet *levelSet = Cache_LevelOpen((uint32_t)levelSelection);
    Scene_LoadLevelRig((uint32_t)levelSelection);
    Scene_ShowLight((uint32_t)levelSelection);
    G_SoundPreload();
    (world->resources.levelIndexResourceHandle) = 0;
    ((world->sceneResources) = (levelSet));
    void **collisionHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_COLLISION, world, (void *)&Scene_BuildCollisionGeometry, &s_collisionText);
    (((world->resources.collisionResourceHandle)) = (void *)(collisionHandle));
    (((world->modelSections)) = (void *)(((uintptr_t)(*(void **)collisionHandle))));
    void **gridBoundsHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_GRID_BOUNDS, world, (void *)&CResource_UnpackRequest, &g_gridBoundsAndSectionsIndexText);
    (((world->resources.gridBoundsResourceHandle)) = (void *)(gridBoundsHandle));
    (((world->gridBoundsAndSections)) = (void *)(((uintptr_t)(*(void **)gridBoundsHandle))));
    const s32 sceneDirectoryEntry = Cache_SectionKey(levelSet, LEVEL_SECTION_SCENE_INDEX);
    (world->sceneDirectoryKey) = sceneDirectoryEntry;
    {
        void *tmp;
        (world->resources.sceneIndexResourceHandle) = Cache_RequestWordCountedResourcePinned(0, (void *)&tmp, sceneDirectoryEntry, &g_sceneIndexResourceTag);
        world->sceneIndexData = tmp;
    }
    load_visibility_sections(world, levelSet);
    (((world->resources.actorLinksResourceHandle)) = (void *)(Cache_RequestSection(levelSet, LEVEL_SECTION_ACTOR_LINKS, world, (void *)&Scene_UnpackVisibilityGeometry, &s_linksText)));
    (((world->resources.levelPathsResourceHandle)) = (void *)(Cache_RequestSection(levelSet, LEVEL_SECTION_LEVEL_PATHS, world, (void *)&Scene_ResolveFrameItemReferences, &s_levelPathsText)));
    /* The level info text is served from the native heap: the node's data word is an asset handle, read through GUEST_GET. */
    void **levelInfoHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_INFO, world, 0, &s_levelInfoText);
    (((world->resources.levelInfoResourceHandle)) = (void *)(levelInfoHandle));
    (((world->levelInfo)) = (void *)(((uintptr_t)(*(void **)levelInfoHandle))));
    Scene_LoadSceneLight(world);
    g_geometryFogEffectEnabled = (s32)(((u32)(u8)((((struct CROMLevel_t *)((world->levelInfo))))->flags) >> 2U) & 1U);
    return levelSet;
}

/* Gives every navigation point its search node. */
static void init_search_nodes(Shared_World *world) {
    const s32 navigationPointCount = (g_navigationGraph.m_nNavNodes);
    if (navigationPointCount <= 0) {
        return;
    }
    NavigationSearchNode *record = Cache_AllocateMemory((s32)((size_t)navigationPointCount * sizeof(NavigationSearchNode)));
    world->resources.searchNodeStorage = record;
    for (s32 i = 0; i < (g_navigationGraph.m_nNavNodes); i++, record++) {
        Portal_InitSearchNode(record, i);
        List_AppendIntrusive(&g_navigationGraph.searchNodes, record);
    }
}

/* The navigation sections are served from the native heap, unpacked once per node: the guest unpack entry is not run. */
static void load_navigation(Shared_World *world, CacheSectionSet *levelSet) {
    void **pointsHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_NAV_POINTS, world, (void *)&CResource_UnpackRequest, &g_levelNavigationResourceNames);
    (((world->resources.navPointsResourceHandle)) = (void *)(pointsHandle));
    NavigationBuffer *points = *(void **)pointsHandle;
    (((g_navigationGraph.points)) = (void *)(((uintptr_t)(*(void **)pointsHandle))));
    (g_navigationGraph.m_nNavNodes) = navigation_record_count(points);
    void **linksHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_NAV_LINKS, world, (void *)&CResource_UnpackRequest, &g_navigationLinksResourceName);
    (((world->resources.navLinksResourceHandle)) = (void *)(linksHandle));
    NavigationBuffer *links = *(void **)linksHandle;
    (((g_navigationGraph.m_pusNavLinks)) = (void *)(((uintptr_t)(*(void **)linksHandle))));
    (g_navigationGraph.m_nNavLinks) = navigation_record_count(links);
    List_InitializeIntrusive(&g_navigationGraph.searchNodes, offsetof(NavigationSearchNode, previous), offsetof(NavigationSearchNode, next));
    init_search_nodes(world);
    void **visionHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_NAV_VISION, world, (void *)&CResource_UnpackRequest, &s_levelNavVisionText);
    (((world->resources.navVisionResourceHandle)) = (void *)(visionHandle));
    NavigationBuffer *vision = *(void **)visionHandle;
    (((g_navigationGraph.links)) = (void *)(((uintptr_t)(*(void **)visionHandle))));
    (g_navigationGraph.visionCount) = navigation_record_count(vision);
}

static void load_sky_and_actors(Shared_World *world, CacheSectionSet *levelSet) {
    void **skyHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_SKY_LAYERS, world, (void *)&CResource_UnpackRequest, &s_skyLayersText);
    (((world->resources.skyLayersResourceHandle)) = (void *)(skyHandle));
    void *skyLayerTable = ((void *)(*(void **)skyHandle));
    (((world->resources.skyLayerEntries)) = ((void *) (((struct StridedTable *)skyLayerTable)->data)));
    (world->resources.skyLayerCount) = (s32) (((struct StridedTable *)(skyLayerTable))->count);
    (world->mode) = 1;
    (((world->actors)) = (void *)(0));
    (world->actorCount) = 0;
    (((world->resources.animatedInstancesResourceHandle)) = (void *)(Cache_RequestSection(levelSet, LEVEL_SECTION_ANIMATED_INSTANCES, world, (void *)&Scene_BuildPlacedActors, &s_animatedInstancesText)));
    Scene_CollectLevelSwitches(world);
}

/* The first 16 actors of definition kind 14. */
static void collect_special_actors(Shared_World *world) {
    LevelActor *actors = (LevelActor *)world->actors;
    s32 found = 0;

    __builtin_memset((void *)world->specialActors, 0, sizeof(world->specialActors));
    for (s32 i = 0; i < (world->actorCount) && found < 16; i++) {
        if (*((char *)(actors[i].definition)) == 14) {
            world->specialActors[found++] = &actors[i];
        }
    }
    world->specialActorCount = found;
}

/* Notes the actors the modes of the match look for, until the flag model ends the search. */
static void collect_primary_actors(Shared_World *world) {
    LevelActor *actors = (LevelActor *)world->actors;

    ((g_sceneSpecialActorTables.primaryModelActor) = (void *)(0));
    for (s32 k = 0; k < 4; k++) {
        g_sceneSpecialActorTables.primaryActors[k] = 0;
    }
    for (s32 i = 0; i < (world->actorCount); i++) {
        const ActorDefinitionModelRecord *definition = ((const ActorDefinitionModelRecord *)(actors[i].definition));
        if (definition->kind == 3) {
            if (Scene_GetModelIdAtIndex(&g_world, definition->flags) == 3031) {
                g_sceneSpecialActorTables.primaryModelActor = &actors[i];
                return;
            }
        } else if (definition->kind == 10) {
            const s32 slot = actors[i].type - 1619;
            if (slot >= 0 && slot < 4) {
                g_sceneSpecialActorTables.primaryActors[slot] = &actors[i];
            }
        }
    }
}

/* Notes the skin actor and up to ten platforms. A level with room left for platforms draws the frag tag skin. */
static void collect_platform_actors(Shared_World *world) {
    LevelActor *actors = (LevelActor *)world->actors;
    s32 platforms = 0;

    ((g_sceneSpecialActorTables.secondaryModelActor) = (void *)(0));
    for (s32 k = 0; k < 10; k++) {
        g_sceneSpecialActorTables.platformActors[k] = 0;
    }
    for (s32 i = 0; i < (world->actorCount) && platforms < 10; i++) {
        const ActorDefinitionModelRecord *definition = ((const ActorDefinitionModelRecord *)(actors[i].definition));
        if (definition->kind == 3) {
            if (definition->flags == 3030) {
                g_sceneSpecialActorTables.secondaryModelActor = &actors[i];
            }
        } else if (definition->kind == 10 && actors[i].type == 1614) {
            g_sceneSpecialActorTables.platformActors[platforms++] = &actors[i];
        }
    }
    if (platforms < 10) {
        MatchRules_DrawFragTagSkin(&g_gameSettings.counters);
    }
}

/* Runs the type update of every actor and player, then the first controller step of every actor. */
static void start_actors(Shared_World *world) {
    (world->mode) = 2;
    Scene_UpdatePendingObjects(world);
    (world->mode) = 3;
    for (s32 i = world->actorCapacity, count = world->actorCount; i < count; i++) {
        Gobjinst_DispatchActorTypeUpdate((u8 *)world->actors + (size_t)i * sizeof(LevelActor));
    }
    for (SharedPlayer *player = g_gameSession.menu->m_ActiveList.head; player; player = ((SharedPlayer *)player)->next) {
        Gobjinst_DispatchActorTypeUpdate(player);
        Gobjinst_DispatchActorTypeUpdate(&player->weapon);
        ((AiController *)player->aiController)->current = Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0);
    }
    Scene_DispatchSelectedEntityKinds(world);
    for (s32 i = world->actorCapacity, count = world->actorCount; i < count; i++) {
        void *levelActor = (void *)((u8 *)world->actors + (size_t)i * sizeof(LevelActor));
        /* The pace of one actor stays with it. */
        Gobjinst_UpdateActorRootDisplacement(levelActor, Gobjinst_UpdateActorController(levelActor, g_frameElapsedTime));
    }
}

/* Initializes scene resources, actors, and game mode state. */
static uint64_t s_level_loads;

uint64_t Scene_LevelLoads(void) {
    return s_level_loads;
}

void Scene_LoadLevelResources(void *table, s32 target, s32 allowTransition) {
    Shared_World *world = table;

    s_level_loads++;
    (world->resources.minimumCollisionY) = k_initialMinimumCollisionY;
    if ((world->level) != -1) {
        Scene_DispatchAndRecycleQueuedTriggers(table);
    }
    (world->resources.sceneLoadResetState) = 0;
    show_level_intro(world, allowTransition);
    release_previous_level(world);
    reset_scene_pools(world);
    start_players();
    const s32 levelSelection = select_level(world, target, allowTransition);
    CacheSectionSet *levelSet = open_level(world, levelSelection);
    load_navigation(world, levelSet);
    load_sky_and_actors(world, levelSet);
    collect_special_actors(world);
    collect_primary_actors(world);
    collect_platform_actors(world);
    start_actors(world);
    Chickens_MatchStart(world);
    Portal_LinkNavigationObjects(&g_navigationGraph);
    Portal_AssignPlatformEndpoints(&g_navigationGraph);
    (world->mode) = 4;
    Player_RefreshActivePlayerSceneState(g_gameSession.menu);
    struct ScreenMessageOwner *group = g_gameSession.players;
    Pools_InitGroupPools(group);
    Camera_UpdateViewportLayoutAndBounds(group);
    Scene_RegisterMatchTextures(world);
}

/* Native resident constant storage; absolute access symbols retain their addresses. */

/* SCENE_2.CPP */
/* Spawns an entity through Link_DispatchTrigger when its bit is set in the current level's placement mask and it either names no flag or its flag in the global flag table g_levelFlagTable is clear. */

extern s32 GetPackSectionSize(s32 *table, s32 index);

void Scene_DispatchEnabledEntityTrigger(Shared_World *world, LevelItem *entity) {
    s32 index;
    s32 level;
    void *mask;
    unsigned char *bits;
    void *flags;
    s32 flag;
    s32 bit;

    index = entity->index;
    level = world->level;
    mask = GetPackSection(GetPackSection(GetPackSection(((void *)(world->bitSections)), 0), level), 2);
#line 756
    GetPackSection(mask, 0);
    GetPackSectionSize(mask, 1);
    bits = GetPackSection(mask, 1);
    bit = (s32)(1U << ((u32)index & 7U));
    if (((u32)bits[index / 8] & (u32)bit) != 0U) {
        if (entity->flag != 0) {
            flag = entity->flag;
            flags = GetPackSection(((void *)(g_world.bitSections)), 1);
#line 764
            GetPackSection(flags, 0);
            if (((unsigned char *)GetPackSection(flags, 1))[flag] != 0) {
                return;
            }
        }
        Link_DispatchTrigger((struct Trigger *)entity);
    }
}

/* A resource's block set: the count of blocks and the byte offset of each from the set's start. */

/* A run of equal-sized records: record size, count, then the records. */
typedef struct RecordSet {
    s32 size;
    s32 count;
} RecordSet;
/* Two s32 words (size, count) = 8 bytes, the header every pack record set starts with. */
_Static_assert(sizeof(RecordSet) == 8, "record set record");

/* A simple (animated, unlit-by-grid) instance as the level resource stores it. */

/* A light volume as the level resource stores it. */
typedef struct LightVolumeRecord {
    u8 data[76];
} LightVolumeRecord;

extern s32 GetPackSize(void *table);
extern void *Cache_AllocResourceBlock(s32 pool, void *handle, s32 size);
extern void Cache_ReplaceResourceBlock(s32 pool, void *handle, void *block);

extern void Statinst_InitializePlacedProp(PlacedProp *prop, PackedPlacedPropDefinition *record, s32 owner, char *segments, f32 spacing);
extern void Statinst_InitPlacedProp(PlacedProp *prop, PlacedPropRecord *record, s32 owner, char *segments);
extern void Simple_InitSimpleInstance(StaticObject *instance, CROMSimpleInstance *record, s32 owner, char *segments);
extern void Lighting_DecodeBoxTransform(SceneLightVolume *volume, LightVolumeRecord *record);

#define ALIGN8(size) ((s32)(((size_t)(size) + 7U) & ~(size_t)7U))

/* The light sampler holds one weight and one direction for each volume it is given. */
enum { VOLUMES_PER_SECTOR = 128 };

/* Whether the instance's bit is set in the current level's instance mask (section 1 of the level's bit sections).
 * The same body as Scene_TestLevelRecordStateBit; the ROM inlines it here. */
static inline s32 Engine_TestInstanceBit(Shared_World *world, StaticObject *instance) {
    s32 index;
    void *sections;
    s32 level;
    void *mask;
    u8 *bits;
    s32 bit;

    index = instance->levelIndex;
    sections = ((void *)(world->bitSections));
#line 824
    level = world->level;
    mask = GetPackSection(GetPackSection(GetPackSection(sections, 0), level), 1);
    GetPackSection(mask, 0);
    GetPackSectionSize(mask, 1);
    bits = GetPackSection(mask, 1);
    bit = (s32)(1U << ((u32)index & 7U));
    return ((u32)bits[index / 8] & (u32)bit) != 0U;
}

/* Builds a level's placed instances into one pool block of five sections: props (efficient then static records),
 * simple instances (flagged when the level's instance mask has their bit), light volumes, and a copy of the bit set.
 * Each simple instance then takes its lighting from the volumes at half its actor height. */
void Scene_BuildPlacedInstances(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    Shared_World *world = (Shared_World *)argument;
    void ***handle = (void ***)loadRequest;
    SceneLightVolume *volumeList[VOLUMES_PER_SECTOR];
    CVector3 position;
    Pack *bitSet;
    RecordSet *efficientSet;
    RecordSet *simpleSet;
    RecordSet *volumeSet;
    char *base;
    s32 staticCount;
    s32 simpleCount;
    s32 volumeCount;
    s32 staticSize;
    s32 simpleSize;
    s32 volumeSize;
    s32 bitSize;
    PlacedPropRecord *statics;
    StaticObject *simples;
    char *segments;
    void **block;
    Pack *source;
    RecordSet *staticSet;
    s32 efficientCount;
    Pack *blocks;
    char *dst;
    s32 offset;
    s32 n;
    s32 i;
    s32 j;
    s32 k;
    PlacedProp *props;
    PackedPlacedPropDefinition *efficient;
    CROMSimpleInstance *simpleRecords;
    LightVolumeRecord *volumeRecords;
    SceneLightVolume *volumes;
    RecordSet *built;
    RecordSet *objects;

    if (Ppdecom_UnpackResource(handle, 1) != 0) {
        source = ((Pack *)(*(void **)((void *)(*(void **)handle))));
#line 876
        efficientSet = GetPackSection(source, 0);
        efficientCount = efficientSet->count;
        staticSet = GetPackSection(source, 1);
        staticCount = staticSet->count;
        staticSize = ALIGN8((size_t)(efficientCount + staticCount) * sizeof(PlacedProp) + sizeof(RecordSet));
        simpleSet = GetPackSection(source, 2);
        simpleCount = simpleSet->count;
        simpleSize = ALIGN8((size_t)simpleCount * sizeof(StaticObject) + sizeof(RecordSet));
        volumeSet = GetPackSection(source, 3);
        volumeCount = volumeSet->count;
        if (volumeCount < 0 || volumeCount > VOLUMES_PER_SECTOR) {
            G_Fatal("a sector holds %d light volumes, outside 0 to %d", (int)volumeCount, VOLUMES_PER_SECTOR);
        }
        volumeSize = ALIGN8((size_t)volumeCount * sizeof(SceneLightVolume) + sizeof(RecordSet));
        bitSet = GetPackSection(source, 4);
        bitSize = ALIGN8((size_t)bitSet->count * sizeof(s32) + sizeof(RecordSet));
        block = (void **)Cache_AllocResourceBlock(0, (void *)handle, staticSize + 24 + simpleSize + volumeSize + bitSize);
        if (block != 0) {
            n = 0;
            offset = 24;
            blocks = ((Pack *)(*(void **)block));
#line 894
            dst = (char *)blocks + offset;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            TransposeRecords(efficientSet, dst, 1);
            TransposeRecords(staticSet, dst, 1);
            ((RecordSet *)(void *)dst)->size = sizeof(PlacedProp);
            ((RecordSet *)(void *)dst)->count = efficientCount + staticCount;
            efficient = (PackedPlacedPropDefinition *)(efficientSet + 1);
            objects = GetPackSection(((void *)(world->modelSections)), 2);
#line 901
            statics = (PlacedPropRecord *)(staticSet + 1);
            props = (PlacedProp *)(void *)(dst + 8);
            base = (char *)blocks;
            segments = (char *)(objects + 1);
            for (i = 0; i < efficientCount; i++) {
                Statinst_InitializePlacedProp(&props[i], &efficient[i],
                                 GetDirectoryEntry(((int *)(world->indexedDirectory)), world->indexedBank, efficient[i].id),
#line 908
                                 segments, ((struct CROMLevel_t *)(world->levelInfo))->m_GridDistance);
#line 909
            }
            for (j = 0; j < staticCount; j++) {
                Statinst_InitPlacedProp(&props[j + efficientCount], &statics[j],
                                 GetDirectoryEntry(((int *)(world->indexedDirectory)), world->indexedBank, statics[j].id),
#line 913
                                 segments);
            }

            offset += staticSize;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            built = (RecordSet *)(void *)(base + offset);
            TransposeRecords(simpleSet, built, 1);
            built->size = sizeof(StaticObject);
            built->count = simpleCount;
            simpleRecords = (CROMSimpleInstance *)(simpleSet + 1);
            simples = (StaticObject *)(void *)(built + 1);
            for (k = 0; k < simpleCount; k++) {
                Simple_InitSimpleInstance(&simples[k], &simpleRecords[k],
                                 GetDirectoryEntry(((int *)(world->indexedDirectory)), world->indexedBank, simpleRecords[k].type),
#line 927
                                 segments);
                if (Engine_TestInstanceBit(world, &simples[k])) {
                    simples[k].flags = (__typeof__(simples[k].flags))((u32)simples[k].flags | 1U);
                }
            }

            offset += simpleSize;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            built = (RecordSet *)(void *)(base + offset);
            TransposeRecords(volumeSet, built, 1);
            built->size = sizeof(SceneLightVolume);
            built->count = volumeCount;
            volumeRecords = (LightVolumeRecord *)(volumeSet + 1);
            volumes = (SceneLightVolume *)(built + 1);
            for (i = 0; i < volumeCount; i++) {
                Lighting_DecodeBoxTransform(&volumes[i], &volumeRecords[i]);
            }

            offset += volumeSize;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            memcpy(base + offset, bitSet, (size_t)GetPackSize(bitSet));

            blocks->count = n++;
            offset += bitSize;
            blocks->offsets[blocks->count] = offset;

            for (i = 0; i < volumeCount; i++) {
                volumeList[i] = &volumes[i];
            }
            for (k = 0; k < simpleCount; k++) {
                position.x = simples[k].position.x;
                position.y = simples[k].position.y + Gobjinst_GetActorHeight(&simples[k]) * 0.5f;
                position.z = simples[k].position.z;
                Scene_SampleVolumeLighting((void *)volumeList,volumeCount, &position, &simples[k].particleLights);
            }
        }
        Cache_ReplaceResourceBlock(0, (void *)handle, (void *)block);
    }
}

#include "SCENE/SCENE_STEP.H"
extern void Playerai_UpdatePlayerRenderResources(void *pool, void *world);
extern void Scene_RegisterActorInSceneLists(Shared_World *world, LevelActor *object);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world);


static bool spans_meet(f32 low, f32 high, f32 otherLow, f32 otherHigh) {
    return low < otherHigh && otherLow < high;
}

/* Whether the actor's bounding box overlaps the box. */
static bool actor_overlaps(const LevelActor *actor, const Box *box) {
    const bool across = spans_meet(actor->bounds.min.x, actor->bounds.max.x, box->min.x, box->max.x) &&
                        spans_meet(actor->bounds.min.z, actor->bounds.max.z, box->min.z, box->max.z);
    return across && spans_meet(actor->bounds.min.y, actor->bounds.max.y, box->min.y, box->max.y);
}

/* Whether an actor is in the step: by its definition, the step volume and a running cinema. */
static s32 steps_now(const LevelActor *actor, const ActorDefinitionHeader *definition, u32 mask) {
    s32 visible = 0;

    if (((u32)definition->gate & mask) != 0U) {
        visible = definition->kind == 14 ? Scene_StepVolumeHolds(&actor->position0)
                                         : actor_overlaps(actor, &g_stepVolumeBounds);
    }
    if (Cinema_IsSequenceInWindow() && g_playerSequenceWindowEnabled) {
        if (((u32)definition->gate & 0x200U) == 0U) {
            return 0;
        }
    } else if (((u32)definition->gate & 0x100U) == 0U && definition->kind != 11 && definition->kind != 14) {
        return 0;
    }
    return visible;
}

/* Copies the old bit 31 of the flags into bit 15. */
static void keep_last_step(LevelActor *actor) {
    if (actor->flags < 0) {
        actor->flags = (__typeof__(actor->flags))((u32)actor->flags | 0x8000U);
    } else {
        actor->flags = (__typeof__(actor->flags))((u32)actor->flags & ~0x8000U);
    }
}

/* Per step scan over the world's actors. Rebuilds the lists of registered, interactive, mover, flagged and per-model
 * actors from the actors in the step volume, copies each actor's old bit 31 into bit 15 of its flags, then culls the
 * scene's effects. No camera takes part, so the actors that step are the same wherever a player looks. */
void Scene_UpdateActorVisibility(Shared_World *world) {
    const u32 mask = g_gameSettings.sceneMask;
    world->registeredCount = 0;
    world->kind1Count = 0;
    world->flaggedCount = 0;
    Playerai_UpdatePlayerRenderResources(g_gameSession.menu, world);
    LevelActor *actors = ((LevelActor *)(world->actors));
    const s32 end = world->actorCount;
    for (s32 i = world->actorCapacity; i < end; i++) {
        LevelActor *actor = &actors[i];
        if (((u32)actor->flags & 0x100U) == 0U) {
            continue;
        }
        const ActorDefinitionHeader *definition = ((const ActorDefinitionHeader *)(actor->definition));
        const s32 visible = steps_now(actor, definition, mask);
        keep_last_step(actor);
        if (!visible) {
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags & 0x7FFFFFFFU);
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags & ~0x200U);
            continue;
        }
        actor->flags = (__typeof__(actor->flags))((u32)actor->flags | 0x80000000U);
        if (definition->kind != 14) {
            Scene_RegisterActorInSceneLists(world, actor);
        }
    }
    Animpool_UpdateSceneEffects((struct CAnimPool *)world->effectPool, world);
    Chickens_Register(world);
    world->kind1Cursor++;
    if (world->kind1Cursor >= world->kind1Count) {
        world->kind1Cursor = 0;
    }
}

/* 800CA2FC.CPP */
/* ROM-grounded data: src/g_scene_UpdateActorVisibilityConstantWords_SceneLoadlevelresources.c */
const float g_scene_UpdateActorVisibilityConstantWords[1] = {
    3000.0f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
