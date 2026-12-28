#include <stdio.h>
#include <string.h>
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAME_SESSION.H"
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
#include "COMMON/LEVEL.H"
#include "COMMON/LEVEL_ACTOR.H"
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
#include "SCENE/LEVEL_SECTIONS.H"
#include "assets/pack_overlay.h"
#include "renderer/r_level_light.h"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/OBJRECAT5F14.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/SHOWCASE.H"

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
        R_RigSet(&rig);
    } else if (status == MOTECH_ERR_NOT_FOUND) {
        R_RigClear();
    } else {
        G_Fatal("the lighting overlay of level %u is not valid, status %d", (unsigned)id, status);
    }
}

/* Hands the renderer the light profile of the level with its baked light. A level without a profile keeps its rig. A profile
 * without its bake, or either one broken, stops the run. */
static void Scene_LoadLevelLight(uint32_t id) {
    Pack_LightProfile profile;
    Pack_BakedLight bake = {0};
    char why[256];
    R_LevelLightClear();
    int status = Pack_LightProfileLoad(Scene_LevelsVfs(), id, &profile, why, sizeof why);
    if (status == MOTECH_ERR_NOT_FOUND)
        return;
    if (status == MOTECH_OK)
        status = Pack_BakedLightLoad(Scene_LevelsVfs(), id, &profile.level.style, &bake, why, sizeof why);
    if (status != MOTECH_OK)
        G_Fatal("the light of level %u is not valid, status %d: %s", (unsigned)id, status, why);
    status = R_LevelLightSet(&profile, &bake);
    if (status != MOTECH_OK)
        G_Fatal("the baked light of level %u does not belong to its light profile, status %d", (unsigned)id, status);
    /* A recording names the light it shows. */
    (void)fprintf(stderr, "light: level %u has the profile %s\n", (unsigned)id, profile.digest);
}

/* SCENE.CPP */
/* Unknown data types are explicit unresolved contracts, never guessed s32. */

extern void Nav_ResetPlayerState(s32 *state);
extern void Portal_AssignPlatformEndpoints(CNavData *graph);
extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *point);
extern void * Playerai_GetPlayerByIndex(void *world, u32 playerIndex);
extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);
extern void Gobjinst_UpdateActorRootDisplacement(void *, f32);
extern void Gobjinst_DispatchActorTypeUpdate(void *);
extern f32 Gobjinst_UpdateActorController(void *, f32);
extern struct CacheResourceBlockView * Cache_AllocateResource(s32 unusedCache, s32 byteCount, u32 allocationFlags, void *context);
extern void Cache_DrainAndCompactResources(s32);
extern void *Cache_RequestWordCountedResourcePinned(s32, void *, s32, void *);
extern void **Cache_RequestPackSection(s32 cacheAddress, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);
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
extern s32 Cache_WaitForResourceLoads(void *);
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
extern unsigned char g_resourceCacheWorker[];
extern unsigned char g_spatialSoundPoolNodes[];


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

/* Initializes scene resources, actors, and game mode state. */
void Scene_LoadLevelResources(void *table, s32 target, s32 allowTransition) {
    Shared_World *world = table;
    s32 *unusedPointer3;
    struct CacheResourceBlockView *resourceResult;
    s32 actorCount;
    s32 unusedInteger4;
    s32 previousStageId;
    s32 navigationPointCount;
    s32 primaryDefinitionType;
    s32 secondaryDefinitionType;
    CacheSectionSet *levelSet;
    s32 sceneDirectoryEntry;
    s32 visibilityResourceKey;
    s32 levelCount;
    s32 stageIdForFlags;
    s32 stageIdForPoolSize;
    s32 unusedInteger5;
    intptr_t actorScanCursor;
    s32 i;
    s32 j;
    s32 count;
    s32 kind_actor;
    s32 kind_654;
    s32 kind_653;
    s32 kind_655;
    s32 second_type3;
    s32 second_type10;
    s32 second_kind_bd6;
    s32 second_kind_64e;
    s32 header_copy0;
    s32 header_copy1;
    s32 header_copy2;
    s32 header_copy3;
    s32 header_copy4;
    s32 header_copy5;
    NavigationSearchNode *record;
    s32 loop_buffer;
    s32 actorByteOffset;
    s32 actorIndex;
    s32 k;
    s32 initializationIndex;
    s32 unusedInteger6;
    s32 finalActorByteOffset;
    s32 transitionAllowed;
    s32 levelSelection;
    s32 kind_656;
    s32 hasSelectedActorCapacity;
    s32 primarySlotByteOffset;
    s32 secondarySlotByteOffset;
    s32 hasSecondaryActorCapacity;
    s32 actorIterationIndex;
    s32 actor_kind_bd7;
    s32 first_actor_kind;
    s32 actor_type3;
    s32 unusedInteger7;
    s32 kind;
    u8 statusBarKind;
    void **sceneResourceHandle;
    void **levelInfoHandle;
    void **navigationPointsHandle;
    void **navigationLinksHandle;
    void **navigationVisionHandle;
    void **skyLayersHandle;
    void **collisionHandle;
    void **gridBoundsHandle;
    void *unusedPointer8;
    void *unusedPointer9;
    struct ScreenMessageOwner *group;
    NavigationBuffer *navigationPoints;
    NavigationBuffer *navigationLinks;
    NavigationBuffer *navigationVision;

    void *levelActor;
    struct ScenePlayerResourceView *scene_actor_ptr;
    struct SceneResourceSixWordRecord *visibilityHeader;
    void *skyLayerTable;
    ActorDefinitionModelRecord *primaryActorDefinition;
    ActorDefinitionModelRecord *secondaryActorDefinition;
    void *unusedPointer1;

    void *secondaryActor;
    void *unusedPointer2;
    SharedPlayer *playerActor;

    levelSelection = target;
    (world->resources.minimumCollisionY) = k_initialMinimumCollisionY;
    transitionAllowed = allowTransition;
    if ((world->level) != -1) {
        Scene_DispatchAndRecycleQueuedTriggers(table);
    }
    (world->resources.sceneLoadResetState) = 0;
    /* A level flies its camera before a match, not before a demo, unless g_introLoop asks a demo for it too. */
    if ((Cinema_IsSequenceActive() == 0) && (transitionAllowed != 0) && ((world->selectionFlags) != 0) && (g_gameSettings.counters.transitionActive == 0 || G_ShowcaseIntroAsked())) {
        Scene_ResetTransitionViewport();
        previousStageId = (world->selectionValues[0]);
        if ((u32) (previousStageId - 3010) < 351U) {
            Menu_TriggerTrackEvent(((previousStageId - 3010) / 10) + 601);
        }
        Scene_ShowResultsGoal();
    }
    Scene_UnlockActiveSectionResources(table);
    (world->mode) = 0;
    Cache_WaitForResourceLoads(&g_resourceCacheWorker);
    Fighter_LevelLeft();
    Scene_ReleaseCachedLevelData(table);
    Cache_DrainAndCompactResources(0);
    if ((world->level) != -1) {
        Scene_FreeSceneResources(table);
    }
    (((g_navigationGraph.points)) = (void *)(0));
    (((g_navigationGraph.m_pusNavLinks)) = (void *)(0));
    (((g_navigationGraph.links)) = (void *)(0));
    (g_navigationGraph.m_nNavNodes) = 0;
    (g_navigationGraph.m_nNavLinks) = 0;
    (g_navigationGraph.visionCount) = 0;
    Cache_DrainAndCompactResources(0);
    g_gameLoopFrameCount = 0;
    Cache_SetResourceActivityState(8);
    Scene_ClearSceneObjectCounts(table);
    Batch_InitSlotPool(&world->batchSlotPool, *(void **)(world->slotPoolDefinition));
#line 315
    initializationIndex = 0;
    Effect_InitEffectPool(&world->system11778);
    Ovlgame_InitializeSceneEffectPool(&world->effectPool[0]);
    Hud_InitializeWorldActorPools((struct RibbonWorld *)&g_actorParticleScene);
    CCollision_Initialize();
    Ovlgame_InitializeDynamicLightPool(&world->resources.dynamicLightPool);
    Hud_StartPanelMovers(&g_gameSession.hud);
    do {
        playerActor = Playerai_GetPlayerByIndex(g_gameSession.menu, initializationIndex);
        if (playerActor != 0) {
            if ((playerActor->record->enabled == 1) && (playerActor->record->locked == 1)) {
                Nav_ResetPlayerState(((s32 *)(playerActor->aiController)));
#line 329
            }
            if (g_matchRoundCounters.enabled != 0) {
                statusBarKind = playerActor->record->controlMode;
                if (statusBarKind != 0) {
                    if (statusBarKind == 1) {
                        OnScreen_StartFirstStatusBar(&g_gameSession.hud, playerActor, playerActor->record->name);
                    } else if (statusBarKind == 2) {
                        OnScreen_StartSecondStatusBar(&g_gameSession.hud, playerActor, playerActor->record->name);
                    }
                    if (playerActor->record->character == 11) {
                        OnScreen_StartFirstStatusBar(&g_gameSession.hud, playerActor, g_firstStatusBarTarget);
#line 341
                    }
                }
            }
        }
        initializationIndex += 1;
    } while (initializationIndex < 8);
    levelCount = *((s32 *)((world->resourceDirectory)));
#line 348
    if (levelCount < levelSelection) {
        levelSelection = levelCount - 1;
        transitionAllowed = 0;
    }
    (world->level) = levelSelection;
    if (transitionAllowed == 0) {
        (world->selectionFlags) = 0;
    }
    Scene_CopyLevelName(table, levelSelection, &world->resources.levelNameBuffer, 63);
    stageIdForFlags = (world->selectionValues[0]);
    if (stageIdForFlags < 7402) {
        if (stageIdForFlags < 7400) {
            if (stageIdForFlags != 0x1BBC) {
                if (stageIdForFlags < 7101) {
                    if (stageIdForFlags == 0x123A) {
                        goto scene_flag_on;
                    }
                    goto scene_flag_off;
                } else if (stageIdForFlags != 0x1C20) {
                    if (stageIdForFlags == 0x1C84) {
                        goto scene_flag_on;
                    }
                    goto scene_flag_off;
                }
            }
        }
    } else {
        if (stageIdForFlags < 7500) {
            goto scene_flag_off;
        }
        if (stageIdForFlags >= 7502) {
            if (stageIdForFlags >= 7603) {
                goto scene_flag_off;
            }
            if (stageIdForFlags < 7601) {
                goto scene_flag_off;
            }
        }
    }
scene_flag_on:
    (world->visibilityEnabled) = 1;
    goto scene_flag_done;
scene_flag_off:
    (world->visibilityEnabled) = 0;
scene_flag_done:
    stageIdForPoolSize = (world->selectionValues[0]);
    if (stageIdForPoolSize < 7402) {
        if (stageIdForPoolSize < 7400) {
            if (stageIdForPoolSize != 7100) {
                if (stageIdForPoolSize < 7101) {
                    count = 800;
                    if (stageIdForPoolSize == 4666) {
                        goto scene_size_c80;
                    }
                    goto scene_size_done;
                }
                if (stageIdForPoolSize == 7200) {
                    goto scene_size_c80;
                }
                count = 800;
                if (stageIdForPoolSize == 7300) {
                    goto scene_size_c80;
                }
                goto scene_size_done;
            }
        }
        goto scene_size_c80;
    }
    if (stageIdForPoolSize == 7601) {
        goto scene_size_4b0;
    }
    if (stageIdForPoolSize < 7602) {
        if (stageIdForPoolSize < 7502) {
            count = 800;
            if (stageIdForPoolSize < 7500) {
                goto scene_size_done;
            }
            goto scene_size_c80;
        }
        goto scene_size_320;
    }
    count = 800;
    if (stageIdForPoolSize == 7602) {
        goto scene_size_c80;
    }
    goto scene_size_done;
scene_size_c80:
    count = 3200;
    goto scene_size_done;
scene_size_4b0:
    count = 1200;
    goto scene_size_done;
scene_size_320:
    count = 800;
scene_size_done:
    if (g_gameSettings.local != 0) {
        count += 512;
    }
    Cache_DrainAndCompactResources(0);
    resourceResult = Cache_AllocateResource(0, count * 64, 3, &s_matricesText);
    (((world->resources.matrixPoolResourceHandle)) = ((void *)resourceResult));
#line 449
    Batch_InitEntryBatch(&world->matrixPool, resourceResult->data, count);
#line 450
    /* The level opens through Pack_LevelOpen on Sys_Jobs. Its sections are mapped and closed with the scene. */
    levelSet = Cache_LevelOpen((uint32_t)levelSelection);
    Scene_LoadLevelRig((uint32_t)levelSelection);
    Scene_LoadLevelLight((uint32_t)levelSelection);
    (world->resources.levelIndexResourceHandle) = 0;
    ((world->sceneResources) = (levelSet));
    collisionHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_COLLISION, table, &Scene_BuildCollisionGeometry, &s_collisionText);
#line 453
    (((world->resources.collisionResourceHandle)) = (void *)(collisionHandle));
#line 454
    (((world->modelSections)) = (void *)(((uintptr_t)(*(void **)collisionHandle))));
#line 455
    gridBoundsHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_GRID_BOUNDS, table, &CResource_UnpackRequest, &g_gridBoundsAndSectionsIndexText);
#line 456
    (((world->resources.gridBoundsResourceHandle)) = (void *)(gridBoundsHandle));
#line 457
    (((world->gridBoundsAndSections)) = (void *)(((uintptr_t)(*(void **)gridBoundsHandle))));
#line 458
    sceneDirectoryEntry = Cache_SectionKey(levelSet, LEVEL_SECTION_SCENE_INDEX);
#line 459
    (world->sceneDirectoryKey) = sceneDirectoryEntry;
    {
        void *tmp;
        (world->resources.sceneIndexResourceHandle) = Cache_RequestWordCountedResourcePinned(0, (void *)&tmp, sceneDirectoryEntry, &g_sceneIndexResourceTag);
        world->sceneIndexData = tmp;
    }
#line 461
    {
        visibilityResourceKey = Cache_SectionKey(levelSet, LEVEL_SECTION_VISIBILITY);
#line 463
        (world->visibilityResourceKey) = visibilityResourceKey;
        {
            void *tmp;
            (world->resources.visibilityResourceHandle) = Cache_RequestWordCountedResourcePinned(0, (void *)&tmp, visibilityResourceKey, &s_visibilityText);
            ((world->resources.visibilityTable) = (tmp));
        }
#line 465
        sceneResourceHandle = Cache_RequestPackSection(0, (((void *)(world->resources.visibilityTable))), 0, (world->visibilityResourceKey), table, 0, &g_visibilityHeaderResourceTag);
#line 466
        visibilityHeader = ((struct SceneResourceSixWordRecord *)(*(void **)sceneResourceHandle));
#line 467
        *(struct SceneResourceSixWordRecord *)&world->resources.visibilityHeader[0] = *visibilityHeader;
        Cache_ReleaseResource(0, (void *)sceneResourceHandle);
        if ((world->resources.visibilityHeader[4]) != 0 || (world->resources.visibilityHeader[5]) != 0) {
            (world->resources.hasVisibilityPayload) = 1;
        } else {
            (world->resources.hasVisibilityPayload) = 0;
        }
    }
    (((world->resources.actorLinksResourceHandle)) = (void *)(Cache_RequestSection(levelSet, LEVEL_SECTION_ACTOR_LINKS, table, &Scene_UnpackVisibilityGeometry, &s_linksText)));
#line 478
    (((world->resources.levelPathsResourceHandle)) = (void *)(Cache_RequestSection(levelSet, LEVEL_SECTION_LEVEL_PATHS, table, &Scene_ResolveFrameItemReferences, &s_levelPathsText)));
#line 479
    /* The level info text is served from the native heap: the node's data word is an asset handle, read through GUEST_GET. */
    levelInfoHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_INFO, table, 0, &s_levelInfoText);
#line 480
    (((world->resources.levelInfoResourceHandle)) = (void *)(levelInfoHandle));
#line 481
    (((world->levelInfo)) = (void *)(((uintptr_t)(*(void **)levelInfoHandle))));
#line 482
    Scene_LoadSceneLight(table);
    g_geometryFogEffectEnabled = (s32)(((u32)(u8)((((struct CROMLevel_t *)((world->levelInfo))))->flags) >> 2U) & 1U);
    {
        /* The navigation sections are served from the native heap, unpacked once per node: the guest unpack entry is not run. */
        navigationPointsHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_NAV_POINTS, table, &CResource_UnpackRequest, &g_levelNavigationResourceNames);
        (((world->resources.navPointsResourceHandle)) = (void *)(navigationPointsHandle));
        navigationPoints = *(void **)navigationPointsHandle;
        (((g_navigationGraph.points)) = (void *)(((uintptr_t)(*(void **)navigationPointsHandle))));
        (g_navigationGraph.m_nNavNodes) = navigation_record_count(navigationPoints);
        navigationLinksHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_NAV_LINKS, table, &CResource_UnpackRequest, &g_navigationLinksResourceName);
        (((world->resources.navLinksResourceHandle)) = (void *)(navigationLinksHandle));
        navigationLinks = *(void **)navigationLinksHandle;
        (((g_navigationGraph.m_pusNavLinks)) = (void *)(((uintptr_t)(*(void **)navigationLinksHandle))));
        (g_navigationGraph.m_nNavLinks) = navigation_record_count(navigationLinks);
        List_InitializeIntrusive(&g_navigationGraph.searchNodes, offsetof(NavigationSearchNode, previous), offsetof(NavigationSearchNode, next));
        navigationPointCount = (g_navigationGraph.m_nNavNodes);
        if (navigationPointCount > 0) {
            record = Cache_AllocateMemory((s32)((size_t)navigationPointCount * sizeof(NavigationSearchNode)));
            world->resources.searchNodeStorage = record;

            initializationIndex = 0;
            if ((g_navigationGraph.m_nNavNodes) > 0) {
                do {
                    Portal_InitSearchNode(record, initializationIndex);
                    List_AppendIntrusive(&g_navigationGraph.searchNodes, record);
                    record++;
                } while ((g_navigationGraph.m_nNavNodes) > ++initializationIndex);
            }
        }
    }
    navigationVisionHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_NAV_VISION, table, &CResource_UnpackRequest, &s_levelNavVisionText);
    (((world->resources.navVisionResourceHandle)) = (void *)(navigationVisionHandle));
    navigationVision = *(void **)navigationVisionHandle;
    (((g_navigationGraph.links)) = (void *)(((uintptr_t)(*(void **)navigationVisionHandle))));
    (g_navigationGraph.visionCount) = navigation_record_count(navigationVision);
    skyLayersHandle = Cache_RequestSection(levelSet, LEVEL_SECTION_SKY_LAYERS, table, &CResource_UnpackRequest, &s_skyLayersText);
#line 519
    (((world->resources.skyLayersResourceHandle)) = (void *)(skyLayersHandle));
#line 520
    skyLayerTable = ((void *)(*(void **)skyLayersHandle));
#line 521
    (((world->resources.skyLayerEntries)) = ((void *) (((struct StridedTable *)skyLayerTable)->data)));
#line 522
    (world->resources.skyLayerCount) = (s32) (((struct StridedTable *)(skyLayerTable))->count);
    (world->mode) = 1;
    (((world->actors)) = (void *)(0));
#line 525
    (world->actorCount) = 0;
    (((world->resources.animatedInstancesResourceHandle)) = (void *)(Cache_RequestSection(levelSet, LEVEL_SECTION_ANIMATED_INSTANCES, table, &Scene_BuildPlacedActors, &s_animatedInstancesText)));
#line 527
    Scene_CollectLevelSwitches(table);

    i = 0;
    actorScanCursor = (intptr_t)world->actors;
    world->specialActorCount = 0;
    __builtin_memset((void *)world->specialActors, 0, sizeof(world->specialActors));
    actorIterationIndex = 0;

    if ((world->actorCount) > 0) {
        first_actor_kind = 14;
loop_81:
        if (*((char *)((((LevelActor *)(((void *)(actorScanCursor))))->definition))) == first_actor_kind) {
            world->specialActors[i] = (void *)actorScanCursor;
#line 549
            i += 1;
            hasSelectedActorCapacity = i < 16;
        } else {
            hasSelectedActorCapacity = i < 16;
        }
        if (hasSelectedActorCapacity != 0) {
            actorScanCursor = (intptr_t)((LevelActor *)((void *)actorScanCursor) + 1);
#line 557
            actorIterationIndex += 1;
            if (actorIterationIndex < (world->actorCount)) {
                goto loop_81;
            }
        }
    }

    actorIndex = 3;
    scene_actor_ptr = ((struct ScenePlayerResourceView *)((world->actors)));
#line 566
    actor_type3 = 3;
    actor_kind_bd7 = 3031;
    primarySlotByteOffset = 3 * sizeof(void *);

    (world->specialActorCount) = i;
    ((g_sceneSpecialActorTables.primaryModelActor) = (void *)(0));
#line 572
    do {
        ((*(void **)((char *)g_sceneSpecialActorTables.primaryActors + primarySlotByteOffset)) = (void *)(0));
        actorIndex -= 1;
        primarySlotByteOffset -= sizeof(void *);
    } while (actorIndex >= 0);
    actorIndex = 0;
    if ((world->actorCount) > 0) {
        kind_actor = 10;
        kind_654 = 1620;
        kind_653 = 1619;
        kind_655 = 1621;
        kind_656 = 1622;
loop_89:
        primaryActorDefinition = ((ActorDefinitionModelRecord *)(((LevelActor *)scene_actor_ptr)->definition));
#line 587
        primaryDefinitionType = primaryActorDefinition->kind;
        if (primaryDefinitionType == actor_type3) {
            if (Scene_GetModelIdAtIndex(&g_world, primaryActorDefinition->flags) != actor_kind_bd7) {
                goto block_108;
            }
            ((g_sceneSpecialActorTables.primaryModelActor) = (scene_actor_ptr));
#line 593
            goto block_109;
        } else {
            if (primaryDefinitionType == kind_actor) {
                kind = ((LevelActor *)scene_actor_ptr)->type;
                if (kind == kind_654) {
                    goto actor_kind_654;
                }
                if (kind < 1621) {
                    if (kind == kind_653) {
                        goto actor_kind_653;
                    }
                        goto block_108;
                }
                if (kind == kind_655) {
                    goto actor_kind_655;
                }
                if (kind == kind_656) {
                        goto actor_kind_656;
                }
                goto block_108;
actor_kind_653:
                ((g_sceneSpecialActorTables.primaryActors[0]) = (scene_actor_ptr));
#line 615
                goto block_108;
actor_kind_654:
                ((g_sceneSpecialActorTables.primaryActors[1]) = (scene_actor_ptr));
#line 618
                goto block_108;
actor_kind_655:
                ((g_sceneSpecialActorTables.primaryActors[2]) = (scene_actor_ptr));
#line 621
                goto block_108;
actor_kind_656:
                ((g_sceneSpecialActorTables.primaryActors[3]) = (scene_actor_ptr));
#line 624
            }
block_108:
            scene_actor_ptr = ((LevelActor *)(scene_actor_ptr) + 1);
            actorIndex += 1;
            if (actorIndex >= (world->actorCount)) {
                goto block_109;
            }
            goto loop_89;
        }
    } else {
block_109:
        j = 0;
    }

    actorScanCursor = 9;
    secondaryActor = ((void *)((world->actors)));
#line 641
    secondarySlotByteOffset = 9 * sizeof(void *);

    ((g_sceneSpecialActorTables.secondaryModelActor) = (void *)(0));
#line 644
    do {
        ((*(void **)((char *)g_sceneSpecialActorTables.platformActors + secondarySlotByteOffset)) = (void *)(0));
        actorScanCursor -= 1;
        secondarySlotByteOffset -= sizeof(void *);
    } while (actorScanCursor >= 0);
    actorScanCursor = 0;
    if ((world->actorCount) > 0) {
        second_type3 = 3;
        second_kind_bd6 = 3030;
        second_type10 = 10;
        second_kind_64e = 1614;
loop_114:
        secondaryActorDefinition = ((ActorDefinitionModelRecord *)(((LevelActor *)secondaryActor)->definition));
#line 658
        secondaryDefinitionType = secondaryActorDefinition->kind;
        if (secondaryDefinitionType == second_type3) {
            if (secondaryActorDefinition->flags == second_kind_bd6) {
                ((g_sceneSpecialActorTables.secondaryModelActor) = (secondaryActor));
#line 662
            }
        } else if (secondaryDefinitionType == second_type10) {
            if (((LevelActor *)secondaryActor)->type == second_kind_64e) {
                ((g_sceneSpecialActorTables.platformActors[j]) = (secondaryActor));
#line 666
                j += 1;
            }
        }
        hasSecondaryActorCapacity = j < 10;
        if (hasSecondaryActorCapacity != 0) {
            secondaryActor = ((LevelActor *)(secondaryActor) + 1);
            actorScanCursor += 1;
            if (actorScanCursor >= (world->actorCount)) {
                goto block_122;
            }
            goto loop_114;
        }
    } else {
block_122:
        MatchRules_DrawFragTagSkin(&g_gameSettings.counters);
    }
    (world->mode) = 2;
    Scene_UpdatePendingObjects(table);
    actorCount = (world->actorCount);
    actorIndex = (world->actorCapacity);
    (world->mode) = 3;
    if (actorIndex < actorCount) {
        actorByteOffset = (s32)((size_t)actorIndex * sizeof(LevelActor));
        do {
            actorIndex += 1;
            Gobjinst_DispatchActorTypeUpdate(((void *)((world->actors)))+ actorByteOffset);
#line 693
            actorByteOffset += sizeof(LevelActor);
        } while (actorIndex < actorCount);
    }
    for (SharedPlayer *player = g_gameSession.menu->m_ActiveList.head; player; player = ((SharedPlayer *)player)->next) {
        playerActor = (SharedPlayer *)player;
        Gobjinst_DispatchActorTypeUpdate(player);
        Gobjinst_DispatchActorTypeUpdate(&playerActor->weapon);
        ((AiController *)playerActor->aiController)->current = Portal_FindNearestPointIndex(&g_navigationGraph, &playerActor->actor.position0);
    }
    Scene_DispatchSelectedEntityKinds(table);
    actorCount = (world->actorCount);
    k = (world->actorCapacity);
    if (k < actorCount) {
        finalActorByteOffset = (s32)((size_t)k * sizeof(LevelActor));
        do {
            k += 1;

            levelActor = ((void *)((world->actors)))+ finalActorByteOffset;
#line 720
            /* The pace of one actor stays with it. */
            Gobjinst_UpdateActorRootDisplacement(levelActor, Gobjinst_UpdateActorController(levelActor, g_frameElapsedTime));
            finalActorByteOffset += sizeof(LevelActor);
        } while (k < actorCount);
    }

    levelActor = &g_navigationGraph;
    Portal_LinkNavigationObjects(levelActor);
    Portal_AssignPlatformEndpoints(levelActor);
    (world->mode) = 4;
    Player_RefreshActivePlayerSceneState(g_gameSession.menu);
    group = g_gameSession.players;
    Pools_InitGroupPools(group);
    Camera_UpdateViewportLayoutAndBounds(group);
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
        Link_DispatchTrigger(entity);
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
    RecordSet *objects;

    if (Ppdecom_UnpackResource(handle, 1) != 0) {
        source = ((Pack *)(*(void **)((void *)(*(void **)handle))));
#line 876
        efficientSet = GetPackSection(source, 0);
        efficientCount = efficientSet->count;
        staticSet = GetPackSection(source, 1);
        staticCount = staticSet->count;
        staticSize = ALIGN8((efficientCount + staticCount) * sizeof(PlacedProp) + sizeof(RecordSet));
        simpleSet = GetPackSection(source, 2);
        simpleCount = simpleSet->count;
        simpleSize = ALIGN8(simpleCount * sizeof(StaticObject) + sizeof(RecordSet));
        volumeSet = GetPackSection(source, 3);
        volumeCount = volumeSet->count;
        if (volumeCount < 0 || volumeCount > VOLUMES_PER_SECTOR) {
            G_Fatal("a sector holds %d light volumes, outside 0 to %d", (int)volumeCount, VOLUMES_PER_SECTOR);
        }
        volumeSize = ALIGN8(volumeCount * sizeof(SceneLightVolume) + sizeof(RecordSet));
        bitSet = GetPackSection(source, 4);
        bitSize = ALIGN8(bitSet->count * sizeof(s32) + sizeof(RecordSet));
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
            ((RecordSet *)dst)->size = sizeof(PlacedProp);
            ((RecordSet *)dst)->count = efficientCount + staticCount;
            efficient = (PackedPlacedPropDefinition *)(efficientSet + 1);
            objects = GetPackSection(((void *)(world->modelSections)), 2);
#line 901
            statics = (PlacedPropRecord *)(staticSet + 1);
            props = (PlacedProp *)(dst + 8);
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
            TransposeRecords(simpleSet, base + offset, 1);
            ((RecordSet *)(base + offset))->size = sizeof(StaticObject);
            ((RecordSet *)(base + offset))->count = simpleCount;
            simpleRecords = (CROMSimpleInstance *)(simpleSet + 1);
            simples = (StaticObject *)(base + offset + 8);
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
            TransposeRecords(volumeSet, base + offset, 1);
            ((RecordSet *)(base + offset))->size = sizeof(SceneLightVolume);
            ((RecordSet *)(base + offset))->count = volumeCount;
            volumeRecords = (LightVolumeRecord *)(volumeSet + 1);
            volumes = (SceneLightVolume *)(base + offset + 8);
            for (i = 0; i < volumeCount; i++) {
                Lighting_DecodeBoxTransform(&volumes[i], &volumeRecords[i]);
            }

            offset += volumeSize;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            memcpy(base + offset, bitSet, GetPackSize(bitSet));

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

extern void Playerai_UpdatePlayerRenderResources(void *pool, void *world);
extern s32 InstHdr_CanActorReceiveInteraction(void *actor);
extern s32 InstHdr_HasEnabledMotionHooks(void *actor);
extern void Gobjinst_RotatePoseMatrixBuffers(void *actor);
extern f32 Gsky_GetDistanceTo(void *camera, CVector3 *position);
extern s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world);



/* Whether the actor's bounding box overlaps the box. */
#define ACTOR_OVERLAPS(actor, box) ((box)->max.x > (actor)->bounds.min.x && \
    (box)->min.x < (actor)->bounds.max.x && \
    (box)->max.z > (actor)->bounds.min.z && \
    (box)->min.z < (actor)->bounds.max.z && \
    (box)->max.y > (actor)->bounds.min.y && \
    (box)->min.y < (actor)->bounds.max.y)

/* Per-frame visibility scan over the world's actors. Rebuilds the lists of registered, interactive, mover, flagged and
 * per-model actors from the actors that are visible this frame (inside the clip box and the camera frustum, or within
 * range for kind 14), copies each actor's visible bit into bit 15 of its flags, then culls the scene's effects. */

void Scene_UpdateActorVisibility(Shared_World *world) {
    LevelActor *actors;
    LevelActor *actor;
    GameplayCamera *camera;
    ActorDefinitionHeader *definition;
    const Box *clipBox;
    const Box *rangeBox;
    s32 end;
    u32 mask;
    s32 i;
    s32 visible;
    s32 cull;

    mask = g_gameSettings.sceneMask;
    world->registeredCount = 0;
    world->kind1Count = 0;
    world->flaggedCount = 0;
    Playerai_UpdatePlayerRenderResources(g_gameSession.menu, world);
    camera = g_gameSettings.local ? 0 : g_gameSession.players->active.head;
    cull = 0;
    if (Cinema_IsSequenceInWindow() == 0) {
        cull = world->visibilityEnabled == 0;
    }
    i = world->actorCapacity;
    end = world->actorCount;
    actors = ((LevelActor *)(world->actors));
#line 1025
    for (; i < end; i++) {
        clipBox = (const Box *)&g_cameraClipBounds;
        rangeBox = (const Box *)&g_cameraVolumeBounds;
        actor = &actors[i];
        if (((u32)actor->flags & 0x100U) == 0U) {
            continue;
        }
        definition = ((ActorDefinitionHeader *)(actor->definition));
#line 1033
        visible = 0;
        if (((u32)definition->gate & mask) != 0U) {
            if (cull && ((u32)actor->flags & 2U) == 0U && actor->currentTrack.active == 0 &&
                ((u32)actor->flags & 0x400U) == 0U && definition->kind != 3) {
                if (definition->kind == 14) {
                    goto distance_visible;
                }
                if (!InstHdr_CanActorReceiveInteraction(actor)) {
                    if (ACTOR_OVERLAPS(actor, clipBox)) {
                        if (camera != 0) {
                            visible = Visdata_TestBoxAgainstFrustum(camera->clipPlanes, &actor->bounds);
                        } else {
                            visible = 1;
                        }
                    }
                    goto visibility_ready;
                }
            }
            if (definition->kind == 14) {
            distance_visible:
                if (Gsky_GetDistanceTo(camera, &actor->position0) < g_sceneActorVisibilityDistance) {
                    visible = 1;
                }
            } else {
                visible = ACTOR_OVERLAPS(actor, rangeBox);
            }
        }
    visibility_ready:
        if (Cinema_IsSequenceInWindow() && g_playerSequenceWindowEnabled) {
            if (((u32)definition->gate & 0x200U) == 0U) {
                visible = 0;
            }
        } else if (((u32)definition->gate & 0x100U) == 0U &&definition->kind != 11 && definition->kind != 14) {
            visible = 0;
        }
        if (actor->flags < 0) {
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags | 0x8000U);
        } else {
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags & ~0x8000U);
        }
        if (visible) {
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags | 0x80000000U);
            if (definition->kind == 14) {
                continue;
            }
            Gobjinst_RotatePoseMatrixBuffers(actor);
            if (InstHdr_CanActorReceiveInteraction(actor) && world->interactiveCount != 512) {
                ((world->interactive[world->interactiveCount++]) = (actor));
#line 1081
            }
            if (InstHdr_HasEnabledMotionHooks(actor) && world->moverCount != 128) {
                ((world->movers[world->moverCount++]) = (actor));
#line 1084
            }
            if (world->registeredCount < 128) {
                ((world->registered[world->registeredCount++]) = (actor));
#line 1087
            }
            if (world->kind1Count < 64 && ((struct ActorDefinitionFlagsView *)(actor->definition))->kind == 1) {
#line 1089
                ((world->kind1[world->kind1Count]) = (actor));
#line 1090
                actor->behavior.kind1Slot = (__typeof__(actor->behavior.kind1Slot))world->kind1Count++;
            }
            if (world->flaggedCount < 32 && ((u32)actor->flags & 2U) != 0U) {
                ((world->flagged[world->flaggedCount++]) = (actor));
#line 1095
            }
            if (world->kind5Count < 16 && ((struct ActorDefinitionFlagsView *)(actor->definition))->kind == 5) {
#line 1097
                ((world->kind5[world->kind5Count++]) = (actor));
#line 1098
            }
            if (world->model64FCount < 32 && actor->type == 1615) {
                ((world->model64F[world->model64FCount++]) = (actor));
#line 1101
            }
            if (actor->type == 1613 && world->model64DCount < 4) {
                ((world->model64D[world->model64DCount++]) = (actor));
#line 1104
            }
        } else {
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags & 0x7FFFFFFFU);
            actor->flags = (__typeof__(actor->flags))((u32)actor->flags & ~0x200U);
        }
    }
    Animpool_UpdateSceneEffects((struct CAnimPool *)world->effectPool, world);
    world->kind1Cursor++;
    if (world->kind1Cursor >= world->kind1Count) {
        world->kind1Cursor = 0;
    }
}
#undef ACTOR_OVERLAPS

/* 800CA2FC.CPP */
/* ROM-grounded data: src/g_scene_UpdateActorVisibilityConstantWords_SceneLoadlevelresources.c */
const float g_scene_UpdateActorVisibilityConstantWords[1] = {
    3000.0f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
