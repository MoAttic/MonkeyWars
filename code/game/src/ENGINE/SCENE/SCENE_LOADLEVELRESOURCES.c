#include "PORT/STORAGE_VIEW.H"
extern void Scene_SampleVolumeLighting(void *, int, void *, void *);
#include "COMMON/NAVIGATION_GRAPH.H"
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
#include "SCENE/SCENEACTORSTRIDE.H"
#include "SCENE/SCENEGLOBAL.H"
#include "SCENE/SCENEFONTRESOURCES.H"
#include "SCENE/SCENEACTORRESOURCES.H"
#include "SCENE/SCENERESOURCES.H"
#include "SCENE/SCENEPRIMARYACTORS.H"
#include "SCENE/SCENEACTORPREFIX.H"
#include "SCENE/SCENEACTORKIND.H"
#include "SCENE/SCENEACTORTABLES.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "SCENE/SHARED_S2.H"
#include "SCENE/SHAREDRECAT91.H"
#include "SCENE/SHAREDRECAT98.H"
#include "SCENE/SHAREDRECAT94.H"
#include "SCENE/SHARED_S6.H"
#include "SCENE/SHAREDRECAT14.H"
#include "SCENE/SHAREDRECAT10V2.H"
#include "SCENE/SHARED_S9.H"
#include "SCENE/SHARED_S10.H"
#include "SCENE/SHARED_S11.H"
#include "SCENE/SHAREDRECAT8V1.H"
#include "SCENE/SHAREDRECAT1B664V2.H"
#include "SCENE/SHARED_S14.H"
#include "SCENE/SHAREDRECAT1B664V1.H"
#include "SCENE/SHAREDRECATE4V1.H"
#include "SCENE/SHAREDRECAT28V1.H"
#include "SCENE/SHAREDRECAT16E0V3.H"
#include "SCENE/SHARED_S21.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/ITEMRECAT20V1.H"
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
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/OBJB.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/OBJRECAT5F14.H"

/* 80286050_2.CPP */
/* Collects up to sixteen switch objects (descriptor type 0xD) of a world into its switch list, first syncing each one's flag 4 with the switch table g_currentStagePreset when its kind is 0xD34 to 0xD37: model 0xD2B follows table byte 1, models 0xD2C to 0xD2E follow their own table byte, and any other model clears the flag; the flag is set when the byte is zero. */

void Scene_CollectLevelSwitches(SceneLevelSwitchCollectionView *world) {
    SceneSwitchObjectView *object;
    SceneSwitchDescriptor *descriptor;
    s32 found;
    s32 i;

    found = 0;
#if __SIZEOF_POINTER__ > 4
    object = GUEST_GET(world->objects, SceneSwitchObjectView *);
#else
#line 80
    object = world->objects;
#endif
#line 81
    world->switchCount = 0;
    for (i = 15; i >= 0; i--) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(world->switches[i], 0);
#else
#line 83
        world->switches[i] = 0;
#endif
#line 84
    }
    for (i = 0; i < world->count; object++, i++) {
#if __SIZEOF_POINTER__ > 4
        descriptor = GUEST_GET(object->descriptor, SceneSwitchDescriptor *);
#else
#line 86
        descriptor = object->descriptor;
#endif
#line 87
        if (descriptor->type == 13) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_currentStagePreset, u8 *) != 0 && (unsigned)(descriptor->kind - 3380) < 4) {
#else
#line 88
            if (g_currentStagePreset != 0 && (unsigned)(descriptor->kind - 3380) < 4) {
#endif
                switch (descriptor->model) {
                case 3371:
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_currentStagePreset, u8 *)[1] == 0) {
#else
#line 91
                    if (g_currentStagePreset[1] == 0) {
#endif
                        descriptor->flags |= 4;
                    } else {
                        descriptor->flags &= ~4;
                    }
                    break;
                case 3372:
                case 3373:
                case 3374:
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_currentStagePreset, u8 *)[GUEST_GET(object->descriptor, struct SceneSwitchDescriptor *)->model - 3370] == 0) {
#else
#line 100
                    if (g_currentStagePreset[object->descriptor->model - 3370] == 0) {
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(object->descriptor, struct SceneSwitchDescriptor *)->flags |= 4;
#else
#line 101
                        object->descriptor->flags |= 4;
#endif
#line 102
                        break;
                    }
                default:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(object->descriptor, struct SceneSwitchDescriptor *)->flags &= ~4;
#else
#line 105
                    object->descriptor->flags &= ~4;
#endif
#line 106
                    break;
                }
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(world->switches[found], object);
#else
#line 109
            world->switches[found] = object;
#endif
#line 110
            found++;
        }
        if (found >= 16) {
            break;
        }
    }
    world->switchCount = found;
}

/* SCENE.CPP */
/* Unknown data types are explicit unresolved contracts, never guessed s32. */

extern void Nav_ResetPlayerState(s32 *state);
extern void Portal_AssignPlatformEndpoints(CNavData *graph);
extern s32 Portal_FindNearestPointIndex(struct NavigationSearchGraphView *pointSet, void *point);
extern void * Playerai_GetPlayerByIndex(void *world, u32 playerIndex);
extern void Camera_UpdateViewportLayoutAndBounds(RaceViewportState *state);
extern void Gobjinst_UpdateActorRootDisplacement(void *);
extern void Gobjinst_DispatchActorTypeUpdate(void *);
extern void Gobjinst_UpdateActorController(void *);
extern struct CacheResourceBlockView * Cache_AllocateResource(s32 unusedCache, s32 byteCount, u32 allocationFlags, void *context);
extern void Cache_DrainAndCompactResources(s32);
extern s32 Cache_RequestWordCountedResourcePinned(s32, void *, s32, void *);
extern void **Cache_RequestPackSection(s32 cacheAddress, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);
#if __SIZEOF_POINTER__ > 4
extern void **Cache_RequestLevelSection(void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);
#endif
extern s32 Cache_WaitForResourceLoads(void *);
extern void SoundVoicePool_Initialize(void *, void *, s32);
extern void Scene_ShowResultsGoal(void);
extern s32 Scene_GetModelIdAtIndex(void *world, int modelIndex);
extern void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes);
extern void Scene_ClearSceneObjectCounts(void *object);
extern void Scene_UnlockActiveSectionResources(OwnerSceneUnlockActiveSectionResources *owner);
extern void Scene_ResetTransitionViewport(void);
extern void Scene_ReleaseCachedLevelData(Shared_World *world);
extern int SetN64_GetDirectoryEntry(int *directory, int bankOffset, int level);
extern s32 XPlus_NextRandomInteger(void);
extern s32 OnScreen_StartFirstStatusBar(void *widget, s32 owner, s32 target);
extern void OnScreen_StartSecondStatusBar(struct OverlayScriptSecondaryRangeView *hud, s32 owner, s32 target);
extern void Menu_TriggerTrackEvent(int event);
extern void Player_RefreshActivePlayerSceneState(CPlayerPool *pool);
extern void Pools_InitGroupPools(Triple *group);
extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *animationPool);
struct EntryBlock;
struct SlotPool;
struct ActorWorld;
extern void Batch_InitEntryBatch(struct EntryBlock *batch, s32 *entries, s32 count);
extern void Batch_InitSlotPool(struct SlotPool *pool, s32 owner);
extern void Scene_LoadSceneLight(SceneLightLoadView *scene);
extern void Scene_FreeSceneResources(SceneResourceOwnerView *sceneToFree);
extern void Scene_UpdatePendingObjects(ItemsPendingState *pendingWorld);
extern void Scene_DispatchSelectedEntityKinds(Level *level);
extern void Effect_InitEffectPool(EffectSlotPool *world);
extern void Hud_InitializeWorldActorPools(struct ActorWorld *world);
extern void Hud_StartPanelMovers(void *panel);

extern unsigned char g_cResource_UnpackRequestEntry[];
extern unsigned char g_sceneLinksLoaderEntry[];
extern unsigned char g_sceneCollisionLoaderEntry[];
extern unsigned char g_sceneAnimatedInstancesLoaderEntry[];
extern unsigned char g_sceneLevelPathsLoaderEntry[];
extern unsigned char g_resourceCacheWorker[];
extern unsigned char g_spatialSoundPoolNodes[];

extern unsigned char g_tutorialStatusBars[];
#define g_tutorialStatusBars STORAGE_VIEW(g_tutorialStatusBars, struct Shared_SceneResources)
extern struct CGameStatus_t g_matchRoundCounters;
#define g_matchRoundCounters STORAGE_VIEW(g_matchRoundCounters, unsigned char [])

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
extern unsigned char g_sceneSpecialActorTables[];
#define g_sceneSpecialActorTables STORAGE_VIEW(g_sceneSpecialActorTables, struct Shared_SceneActorTables) /* const */

/* const */

/* Initializes scene resources, actors, and game mode state. */
void Scene_LoadLevelResources(void *table, s32 target, s32 allowTransition) {
    s32 *unusedPointer3;
    struct CacheResourceBlockView *resourceResult;
    s32 actorCount;
    s32 unusedInteger4;
    s32 previousStageId;
    s32 resource_count;
    s32 navigationPointCount;
    s32 primaryDefinitionType;
    s32 secondaryDefinitionType;
    s32 resourceKey;
    s32 sceneDirectoryEntry;
    s32 visibilityResourceKey;
    s32 levelCount;
    s32 stageIdForFlags;
    s32 stageIdForPoolSize;
    s32 unusedInteger5;
    s32 actorScanCursor;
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
    Record *record;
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
    void *playerHudProfile;
    void *unusedPointer8;
    void *unusedPointer9;
    void *group;
    struct ResourceKeyView *navigationPoints;
    struct ResourceKeyView *navigationLinks;
    struct ResourceKeyView *navigationVision;
    struct Shared_SceneActorKind *primaryActorKind;
    void *levelActor;
    struct ScenePlayerResourceView *scene_actor_ptr;
    void *playerProfile;
    struct SceneResourceSixWordRecord *visibilityHeader;
    void *skyLayerTable;
    struct SceneActorDefinitionKindView *primaryActorDefinition;
    struct SceneActorDefinitionKindView *secondaryActorDefinition;
    void *unusedPointer1;
    void *selectedActorSlot;
    struct Shared_SceneActorKind *secondaryActorKind;
    void *secondaryActor;
    void *unusedPointer2;
    struct ScenePlayerResourceView *playerActor;
    void *resetCursor;

    levelSelection = target;
    (((struct SceneResourceStateView *)(table))->minimumCollisionY) = k_initialMinimumCollisionY;
    transitionAllowed = allowTransition;
    if ((((struct SceneResourceStateView *)(table))->levelSelection) != -1) {
        Scene_DispatchAndRecycleQueuedTriggers(table);
    }
    (((struct SceneResourceStateView *)(table))->sceneLoadResetState) = 0;
    if ((Cinema_IsSequenceActive() == 0) && (transitionAllowed != 0) && ((((struct SceneResourceStateView *)(table))->gameplayStarted) != 0) && (g_gameSettings.counters.transitionActive == 0)) {
        Scene_ResetTransitionViewport();
        previousStageId = (((struct SceneResourceStateView *)(table))->spawnPlacementKey);
        if ((u32) (previousStageId - 3010) < 351U) {
            Menu_TriggerTrackEvent(((previousStageId - 3010) / 10) + 601);
        }
        Scene_ShowResultsGoal();
    }
    Scene_UnlockActiveSectionResources(table);
    (((struct SceneResourceStateView *)(table))->loadStage) = 0;
    Cache_WaitForResourceLoads(&g_resourceCacheWorker);
    Scene_ReleaseCachedLevelData(table);
    Cache_DrainAndCompactResources(0);
    if ((((struct SceneResourceStateView *)(table))->levelSelection) != -1) {
        Scene_FreeSceneResources(table);
    }
#ifdef RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navPointSet), 0);
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navLinkSet), 0);
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navVisionSet), 0);
#else
    (((struct SceneResourceStateView *)(table))->navPointSet) = 0;
    (((struct SceneResourceStateView *)(table))->navLinkSet) = 0;
    (((struct SceneResourceStateView *)(table))->navVisionSet) = 0;
#endif
    (((struct SceneResourceStateView *)(table))->navPointCount) = 0;
    (((struct SceneResourceStateView *)(table))->navLinkCount) = 0;
    (((struct SceneResourceStateView *)(table))->navVisionCount) = 0;
#endif
    Cache_DrainAndCompactResources(0);
    g_gameLoopFrameCount = 0;
    Cache_SetResourceActivityState(8);
    Scene_ClearSceneObjectCounts(table);
#if __SIZEOF_POINTER__ > 4
    Batch_InitSlotPool(&((struct SceneResourceStateView *)table)->batchSlotPool, *GUEST_GET((((struct SceneResourceStateView *)(table))->slotPoolDefinition), s32 *));
#else
#line 314
    Batch_InitSlotPool(&((struct SceneResourceStateView *)table)->batchSlotPool, *(((struct SceneResourceStateView *)(table))->slotPoolDefinition));
#endif
#line 315
    initializationIndex = 0;
    Effect_InitEffectPool(&((struct SceneResourceStateView *)table)->effectPool);
    Ovlgame_InitializeSceneEffectPool(&((struct SceneResourceStateView *)table)->sceneEffectPool);
    Hud_InitializeWorldActorPools(&g_tutorialStatusBars.actors);
    CCollision_Initialize();
    Ovlgame_InitializeDynamicLightPool(&((struct SceneResourceStateView *)table)->dynamicLightPool);
    SoundVoicePool_Initialize(&g_soundVoicePoolGlobalState, &g_spatialSoundPoolNodes, 15);
    Hud_StartPanelMovers(&g_tutorialStatusBars);
    do {
        playerActor = Playerai_GetPlayerByIndex(&g_playerViewRenderContext, initializationIndex);
        if (playerActor != 0) {
#if __SIZEOF_POINTER__ > 4
            playerProfile = GUEST_GET(playerActor->profile, void *);
#else
#line 326
            playerProfile = playerActor->profile;
#endif
#line 327
            if ((((struct LevelResourceLoadFlags *)playerProfile)->loadFlagFirst == 1) && (((struct LevelResourceLoadFlags *)playerProfile)->loadFlagSecond == 1)) {
#if __SIZEOF_POINTER__ > 4
                Nav_ResetPlayerState(GUEST_PTR(playerActor->controllerState, s32 *));
#else
#line 328
                Nav_ResetPlayerState(GUEST_PTR(playerActor->controllerState, void *));
#endif
#line 329
            }
            if ((((struct SceneSpecialActorModeView *)(&g_matchRoundCounters))->statusBarsEnabled) != 0) {
#if __SIZEOF_POINTER__ > 4
                playerHudProfile = GUEST_GET(playerActor->profile, void *);
#else
#line 331
                playerHudProfile = playerActor->profile;
#endif
#line 332
                statusBarKind = (((struct SceneStatusBarModeView *)(playerHudProfile))->statusBarMode);
                if (statusBarKind != 0) {
                    if (statusBarKind == 1) {
#if __SIZEOF_POINTER__ > 4
                        OnScreen_StartFirstStatusBar(&g_tutorialStatusBars, GUEST_WORD(s32, playerActor), GUEST_WORD(s32, &((struct SceneStatusBarModeView *)playerHudProfile)->address84));
                    } else if (statusBarKind == 2) {
                        OnScreen_StartSecondStatusBar(&g_tutorialStatusBars, GUEST_WORD(s32, playerActor), GUEST_WORD(s32, &((struct SceneStatusBarModeView *)playerHudProfile)->address84));
                    }
                    if (GUEST_GET(playerActor->profile, struct ScenePlayerProfileView *)->characterKind == 11) {
                        OnScreen_StartFirstStatusBar(&g_tutorialStatusBars, GUEST_WORD(s32, playerActor), g_firstStatusBarTarget);
#else
#line 335
                        OnScreen_StartFirstStatusBar(&g_tutorialStatusBars, GUEST_WORD(int, playerActor), GUEST_WORD(int, &((struct SceneStatusBarModeView *)playerHudProfile)->address84));
                    } else if (statusBarKind == 2) {
                        OnScreen_StartSecondStatusBar(&g_tutorialStatusBars, GUEST_WORD(int, playerActor), GUEST_WORD(int, &((struct SceneStatusBarModeView *)playerHudProfile)->address84));
                    }
                    if (playerActor->profile->characterKind == 11) {
                        OnScreen_StartFirstStatusBar(&g_tutorialStatusBars, GUEST_WORD(int, playerActor), g_firstStatusBarTarget);
#endif
#line 341
                    }
                }
            }
        }
        initializationIndex += 1;
    } while (initializationIndex < 8);
#if __SIZEOF_POINTER__ > 4
    levelCount = *GUEST_GET((((struct SceneResourceStateView *)(table))->levelDirectory), s32 *);
#else
#line 347
    levelCount = *(((struct SceneResourceStateView *)(table))->levelDirectory);
#endif
#line 348
    if (levelCount < levelSelection) {
        levelSelection = levelCount - 1;
        transitionAllowed = 0;
    }
    (((struct SceneResourceStateView *)(table))->levelSelection) = levelSelection;
    if (transitionAllowed == 0) {
        (((struct SceneResourceStateView *)(table))->gameplayStarted) = 0;
    }
    Scene_CopyLevelName(table, levelSelection, &((struct SceneResourceStateView *)table)->levelNameBuffer, 63);
    stageIdForFlags = (((struct SceneResourceStateView *)(table))->spawnPlacementKey);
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
    (((struct SceneResourceStateView *)(table))->specialSceneEnabled) = 1;
    goto scene_flag_done;
scene_flag_off:
    (((struct SceneResourceStateView *)(table))->specialSceneEnabled) = 0;
scene_flag_done:
    stageIdForPoolSize = (((struct SceneResourceStateView *)(table))->spawnPlacementKey);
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
    if (g_frontendScreenStatus.settings.local != 0) {
        count += 512;
    }
    Cache_DrainAndCompactResources(0);
    resourceResult = Cache_AllocateResource(0, count << 6, 3, &s_matricesText);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->matrixPoolResourceHandle), (void *)resourceResult);
#else
#line 448
    (((struct SceneResourceStateView *)(table))->matrixPoolResourceHandle) = (void *)resourceResult;
#endif
#line 449
#if __SIZEOF_POINTER__ > 4
    Batch_InitEntryBatch(&((struct SceneResourceStateView *)table)->matrixPool, GUEST_PTR(resourceResult->first, s32 *), count);
#else
#line 449
    Batch_InitEntryBatch(&((struct SceneResourceStateView *)table)->matrixPool, GUEST_PTR(resourceResult->first, void *), count);
#endif
#line 450
#if __SIZEOF_POINTER__ > 4
    resourceKey = SetN64_GetDirectoryEntry((GUEST_GET(((struct SceneResourceStateView *)(table))->levelDirectory, int *)), (((struct SceneResourceStateView *)(table))->levelDirectoryKey), levelSelection);
#else
#line 450
    resourceKey = SetN64_GetDirectoryEntry((((struct SceneResourceStateView *)(table))->levelDirectory), (((struct SceneResourceStateView *)(table))->levelDirectoryKey), levelSelection);
#endif
#line 451
#if __SIZEOF_POINTER__ > 4
    {
        void *tmp;
        (((struct SceneResourceStateView *)(table))->levelIndexResourceHandle) = Cache_RequestWordCountedResourcePinned(0, &tmp, resourceKey, g_levelIndexText);
        GUEST_SET(((struct SceneResourceStateView *)table)->sceneResources, tmp);
    }
#else
#line 451
    (((struct SceneResourceStateView *)(table))->levelIndexResourceHandle) = Cache_RequestWordCountedResourcePinned(0, &((struct SceneResourceStateView *)table)->sceneResources, resourceKey, g_levelIndexText);
#endif
#line 452
#if __SIZEOF_POINTER__ > 4
    collisionHandle = Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 1, resourceKey, table, &g_sceneCollisionLoaderEntry, &s_collisionText);
#else
#line 452
    collisionHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 1, resourceKey, table, &g_sceneCollisionLoaderEntry, &s_collisionText);
#endif
#line 453
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->collisionResourceHandle), collisionHandle);
#else
#line 453
    (((struct SceneResourceStateView *)(table))->collisionResourceHandle) = collisionHandle;
#endif
#line 454
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->collisionData), GUEST_GET_WORD(*(N64cGuestPtr *)collisionHandle));
#else
#line 454
    (((struct SceneResourceStateView *)(table))->collisionData) = (void *) *collisionHandle;
#endif
#line 455
#if __SIZEOF_POINTER__ > 4
    gridBoundsHandle = Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 4, resourceKey, table, &g_cResource_UnpackRequestEntry, &g_gridBoundsAndSectionsIndexText);
#else
#line 455
    gridBoundsHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 4, resourceKey, table, &g_cResource_UnpackRequestEntry, &g_gridBoundsAndSectionsIndexText);
#endif
#line 456
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->gridBoundsResourceHandle), gridBoundsHandle);
#else
#line 456
    (((struct SceneResourceStateView *)(table))->gridBoundsResourceHandle) = gridBoundsHandle;
#endif
#line 457
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->gridBoundsAndSections), GUEST_GET_WORD(*(N64cGuestPtr *)gridBoundsHandle));
#else
#line 457
    (((struct SceneResourceStateView *)(table))->gridBoundsAndSections) = (void *) *gridBoundsHandle;
#endif
#line 458
#if __SIZEOF_POINTER__ > 4
    sceneDirectoryEntry = SetN64_GetDirectoryEntry((GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, int *)), resourceKey, 5);
#else
#line 458
    sceneDirectoryEntry = SetN64_GetDirectoryEntry((((struct SceneResourceStateView *)(table))->sceneResources), resourceKey, 5);
#endif
#line 459
    (((struct SceneResourceStateView *)(table))->sceneDirectoryKey) = sceneDirectoryEntry;
#if __SIZEOF_POINTER__ > 4
    {
        void *tmp;
        (((struct SceneResourceStateView *)(table))->sceneIndexResourceHandle) = Cache_RequestWordCountedResourcePinned(0, &tmp, sceneDirectoryEntry, &g_sceneIndexResourceTag);
        *(u32 *)&((struct SceneResourceStateView *)table)->sceneIndexDataSlot = GUEST_WORD(u32, tmp);
    }
#else
#line 460
    (((struct SceneResourceStateView *)(table))->sceneIndexResourceHandle) = Cache_RequestWordCountedResourcePinned(0, &((struct SceneResourceStateView *)table)->sceneIndexDataSlot, sceneDirectoryEntry, &g_sceneIndexResourceTag);
#endif
#line 461
#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET((((struct SceneResourceStateView *)(table))->sceneResources), s32 *) >= 13) {
#else
#line 461
    if (*(((struct SceneResourceStateView *)(table))->sceneResources) >= 13) {
#endif
#line 462
#if __SIZEOF_POINTER__ > 4
        visibilityResourceKey = SetN64_GetDirectoryEntry((GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, int *)), resourceKey, 12);
#else
#line 462
        visibilityResourceKey = SetN64_GetDirectoryEntry((((struct SceneResourceStateView *)(table))->sceneResources), resourceKey, 12);
#endif
#line 463
        (((struct SceneResourceStateView *)(table))->visibilityResourceKey) = visibilityResourceKey;
#if __SIZEOF_POINTER__ > 4
        {
            void *tmp;
            (((struct SceneResourceStateView *)(table))->visibilityResourceHandle) = Cache_RequestWordCountedResourcePinned(0, &tmp, visibilityResourceKey, &s_visibilityText);
            GUEST_SET(((struct SceneResourceStateView *)table)->visibilityTable, tmp);
        }
#else
#line 464
        (((struct SceneResourceStateView *)(table))->visibilityResourceHandle) = Cache_RequestWordCountedResourcePinned(0, &((struct SceneResourceStateView *)table)->visibilityTable, visibilityResourceKey, &s_visibilityText);
#endif
#line 465
#if __SIZEOF_POINTER__ > 4
        sceneResourceHandle = Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->visibilityTable, void *)), 0, (((struct SceneResourceStateView *)(table))->visibilityResourceKey), table, 0, &g_visibilityHeaderResourceTag);
#else
#line 465
        sceneResourceHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->visibilityTable), 0, (((struct SceneResourceStateView *)(table))->visibilityResourceKey), table, 0, &g_visibilityHeaderResourceTag);
#endif
#line 466
#if __SIZEOF_POINTER__ > 4
        visibilityHeader = GUEST_GET(*(N64cGuestPtr *)sceneResourceHandle, struct SceneResourceSixWordRecord *);
#else
#line 466
        visibilityHeader = *sceneResourceHandle;
#endif
#line 467
        *(struct SceneResourceSixWordRecord *)&((struct SceneResourceStateView *)table)->visibilityHeaderWord0 = *visibilityHeader;
        Cache_ReleaseResource(0, sceneResourceHandle);
        if ((((struct SceneResourceStateView *)(table))->visibilityHeaderWord4) != 0 || (((struct SceneResourceStateView *)(table))->visibilityHeaderWord5) != 0) {
            (((struct SceneResourceStateView *)(table))->hasVisibilityPayload) = 1;
        } else {
            (((struct SceneResourceStateView *)(table))->hasVisibilityPayload) = 0;
        }
    } else {
        (((struct SceneResourceStateView *)(table))->hasVisibilityPayload) = 0;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->actorLinksResourceHandle), Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 7, resourceKey, table, &g_sceneLinksLoaderEntry, &s_linksText));
#else
#line 477
    (((struct SceneResourceStateView *)(table))->actorLinksResourceHandle) = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 7, resourceKey, table, &g_sceneLinksLoaderEntry, &s_linksText);
#endif
#line 478
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->levelPathsResourceHandle), Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 2, resourceKey, table, &g_sceneLevelPathsLoaderEntry, &s_levelPathsText));
#else
#line 478
    (((struct SceneResourceStateView *)(table))->levelPathsResourceHandle) = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 2, resourceKey, table, &g_sceneLevelPathsLoaderEntry, &s_levelPathsText);
#endif
#line 479
#if __SIZEOF_POINTER__ > 4
    /* The level info text is served from the native heap: the node's data word is an asset handle, read through GUEST_GET. */
    levelInfoHandle = Cache_RequestLevelSection((GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 0, resourceKey, table, 0, &s_levelInfoText);
#else
#line 479
    levelInfoHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 0, resourceKey, table, 0, &s_levelInfoText);
#endif
#line 480
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->levelInfoResourceHandle), levelInfoHandle);
#else
#line 480
    (((struct SceneResourceStateView *)(table))->levelInfoResourceHandle) = levelInfoHandle;
#endif
#line 481
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->sceneSettings), GUEST_GET_WORD(*(N64cGuestPtr *)levelInfoHandle));
#else
#line 481
    (((struct SceneResourceStateView *)(table))->sceneSettings) = (void *) *levelInfoHandle;
#endif
#line 482
    Scene_LoadSceneLight(table);
#if __SIZEOF_POINTER__ > 4
    resource_count = *GUEST_GET((((struct SceneResourceStateView *)(table))->sceneResources), s32 *);
#else
#line 483
    resource_count = *(((struct SceneResourceStateView *)(table))->sceneResources);
#endif
#line 484
#if __SIZEOF_POINTER__ > 4
    g_geometryFogEffectEnabled = ((u8) ((GUEST_GET((((struct SceneResourceStateView *)(table))->sceneSettings), struct SceneResourceFlagsView *))->flags) >> 2) & 1;
#else
#line 484
    g_geometryFogEffectEnabled = ((u8) (((struct SceneResourceFlagsView *)(((struct SceneResourceStateView *)(table))->sceneSettings))->flags) >> 2) & 1;
#endif
#line 485
    if (resource_count >= 9) {
#if __SIZEOF_POINTER__ > 4
        /* The navigation sections are served from the native heap, unpacked once per node: the guest unpack entry is not run. */
        navigationPointsHandle = Cache_RequestLevelSection((GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 9, resourceKey, table, &g_cResource_UnpackRequestEntry, &g_levelNavigationResourceNames);
#else
#line 486
        navigationPointsHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 9, resourceKey, table, &g_cResource_UnpackRequestEntry, &g_levelNavigationResourceNames);
#endif
#line 487
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct SceneResourceStateView *)(table))->navPointsResourceHandle), navigationPointsHandle);
#else
#line 487
        (((struct SceneResourceStateView *)(table))->navPointsResourceHandle) = navigationPointsHandle;
#endif
#line 488
#ifdef RAGE_NATIVE_SETTINGS
        if (navigationPointsHandle != 0) {
#if __SIZEOF_POINTER__ > 4
            navigationPoints = GUEST_GET(*(N64cGuestPtr *)navigationPointsHandle, struct SceneResourceKeyedHeaderView *);
            GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navPointSet), GUEST_GET_WORD(*(N64cGuestPtr *)navigationPointsHandle));
#else
            navigationPoints = *navigationPointsHandle;
            (((struct SceneResourceStateView *)(table))->navPointSet) = navigationPoints;
#endif
            (((struct SceneResourceStateView *)(table))->navPointCount) = navigationPoints != 0 ? (s32) navigationPoints->key : 0;
        } else {
            navigationPoints = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navPointSet), 0);
#else
            (((struct SceneResourceStateView *)(table))->navPointSet) = 0;
#endif
            (((struct SceneResourceStateView *)(table))->navPointCount) = 0;
        }
#else
#if __SIZEOF_POINTER__ > 4
        navigationPoints = GUEST_GET(*(N64cGuestPtr *)navigationPointsHandle, struct SceneResourceKeyedHeaderView *);
#else
#line 488
        navigationPoints = *navigationPointsHandle;
#endif
#line 489
#if __SIZEOF_POINTER__ > 4
        /* The set keeps the node's data word, a handle on the native path, never a pinned host pointer. */
        GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navPointSet), GUEST_GET_WORD(*(N64cGuestPtr *)navigationPointsHandle));
#else
#line 489
        (((struct SceneResourceStateView *)(table))->navPointSet) = navigationPoints;
#endif
#line 490
        (((struct SceneResourceStateView *)(table))->navPointCount) = (s32) navigationPoints->key;
#endif
#if __SIZEOF_POINTER__ > 4
        navigationLinksHandle = Cache_RequestLevelSection((GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 10, resourceKey, table, &g_cResource_UnpackRequestEntry, &g_navigationLinksResourceName);
#else
#line 491
        navigationLinksHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 10, resourceKey, table, &g_cResource_UnpackRequestEntry, &g_navigationLinksResourceName);
#endif
#line 492
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct SceneResourceStateView *)(table))->navLinksResourceHandle), navigationLinksHandle);
#else
#line 492
        (((struct SceneResourceStateView *)(table))->navLinksResourceHandle) = navigationLinksHandle;
#endif
#line 493
#ifdef RAGE_NATIVE_SETTINGS
        if (navigationLinksHandle != 0) {
#if __SIZEOF_POINTER__ > 4
            navigationLinks = GUEST_GET(*(N64cGuestPtr *)navigationLinksHandle, struct SceneResourceKeyedHeaderView *);
            GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navLinkSet), GUEST_GET_WORD(*(N64cGuestPtr *)navigationLinksHandle));
#else
            navigationLinks = *navigationLinksHandle;
            (((struct SceneResourceStateView *)(table))->navLinkSet) = navigationLinks;
#endif
            (((struct SceneResourceStateView *)(table))->navLinkCount) = navigationLinks != 0 ? (s32) navigationLinks->key : 0;
        } else {
            navigationLinks = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navLinkSet), 0);
#else
            (((struct SceneResourceStateView *)(table))->navLinkSet) = 0;
#endif
            (((struct SceneResourceStateView *)(table))->navLinkCount) = 0;
        }
#else
#if __SIZEOF_POINTER__ > 4
        navigationLinks = GUEST_GET(*(N64cGuestPtr *)navigationLinksHandle, struct SceneResourceKeyedHeaderView *);
#else
#line 493
        navigationLinks = *navigationLinksHandle;
#endif
#line 494
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navLinkSet), GUEST_GET_WORD(*(N64cGuestPtr *)navigationLinksHandle));
#else
#line 494
        (((struct SceneResourceStateView *)(table))->navLinkSet) = navigationLinks;
#endif
#line 495
        (((struct SceneResourceStateView *)(table))->navLinkCount) = (s32) navigationLinks->key;
#endif
        List_InitializeIntrusive(&((struct SceneResourceStateView *)table)->navigationSearchNodes, 12, 16);
        navigationPointCount = (((struct SceneResourceStateView *)(table))->navPointCount);
        if (navigationPointCount > 0) {
            record = Cache_AllocateMemory(navigationPointCount * 80);

            initializationIndex = 0;
            if ((((struct SceneResourceStateView *)(table))->navPointCount) > 0) {
                do {
                    Portal_InitSearchNode(record, initializationIndex);
                    List_AppendIntrusive(&((struct SceneResourceStateView *)table)->navigationSearchNodes, record);
                    record = (void *)((char *)record + sizeof(NavigationSearchNode));
                } while ((((struct SceneResourceStateView *)table)->navPointCount) > ++initializationIndex);
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET((((struct SceneResourceStateView *)(table))->sceneResources), s32 *) >= 12) {
#else
#line 511
    if (*(((struct SceneResourceStateView *)(table))->sceneResources) >= 12) {
#endif
#line 512
#if __SIZEOF_POINTER__ > 4
        navigationVisionHandle = Cache_RequestLevelSection((GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 11, resourceKey, table, &g_cResource_UnpackRequestEntry, &s_levelNavVisionText);
#else
#line 512
        navigationVisionHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 11, resourceKey, table, &g_cResource_UnpackRequestEntry, &s_levelNavVisionText);
#endif
#line 513
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct SceneResourceStateView *)(table))->navVisionResourceHandle), navigationVisionHandle);
#else
#line 513
        (((struct SceneResourceStateView *)(table))->navVisionResourceHandle) = navigationVisionHandle;
#endif
#line 514
#ifdef RAGE_NATIVE_SETTINGS
        if (navigationVisionHandle != 0) {
#if __SIZEOF_POINTER__ > 4
            navigationVision = GUEST_GET(*(N64cGuestPtr *)navigationVisionHandle, struct SceneResourceKeyedHeaderView *);
            GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navVisionSet), GUEST_GET_WORD(*(N64cGuestPtr *)navigationVisionHandle));
#else
            navigationVision = *navigationVisionHandle;
            (((struct SceneResourceStateView *)(table))->navVisionSet) = navigationVision;
#endif
            (((struct SceneResourceStateView *)(table))->navVisionCount) = navigationVision != 0 ? (s32) navigationVision->key : 0;
        } else {
            navigationVision = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navVisionSet), 0);
#else
            (((struct SceneResourceStateView *)(table))->navVisionSet) = 0;
#endif
            (((struct SceneResourceStateView *)(table))->navVisionCount) = 0;
        }
#else
#if __SIZEOF_POINTER__ > 4
        navigationVision = GUEST_GET(*(N64cGuestPtr *)navigationVisionHandle, struct SceneResourceKeyedHeaderView *);
#else
#line 514
        navigationVision = *navigationVisionHandle;
#endif
#line 515
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->navVisionSet), GUEST_GET_WORD(*(N64cGuestPtr *)navigationVisionHandle));
#else
#line 515
        (((struct SceneResourceStateView *)(table))->navVisionSet) = navigationVision;
#endif
#line 516
        (((struct SceneResourceStateView *)(table))->navVisionCount) = (s32) navigationVision->key;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    skyLayersHandle = Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 6, resourceKey, table, &g_cResource_UnpackRequestEntry, &s_skyLayersText);
#else
#line 518
    skyLayersHandle = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 6, resourceKey, table, &g_cResource_UnpackRequestEntry, &s_skyLayersText);
#endif
#line 519
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->skyLayersResourceHandle), skyLayersHandle);
#else
#line 519
    (((struct SceneResourceStateView *)(table))->skyLayersResourceHandle) = skyLayersHandle;
#endif
#line 520
#if __SIZEOF_POINTER__ > 4
    skyLayerTable = GUEST_GET(*(N64cGuestPtr *)skyLayersHandle, void *);
#else
#line 520
    skyLayerTable = *skyLayersHandle;
#endif
#line 521
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->skyLayerEntries), (void *) (&((struct ScenePackedResourceTableView *)skyLayerTable)->address8));
#else
#line 521
    (((struct SceneResourceStateView *)(table))->skyLayerEntries) = (void *) (&((struct ScenePackedResourceTableView *)skyLayerTable)->address8);
#endif
#line 522
    (((struct SceneResourceStateView *)(table))->skyLayerCount) = (s32) (((struct ScenePackedResourceTableView *)(skyLayerTable))->count);
    (((struct SceneResourceStateView *)(table))->loadStage) = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD((((struct SceneResourceStateView *)(table))->levelActors), 0);
#else
#line 524
    (((struct SceneResourceStateView *)(table))->levelActors) = 0;
#endif
#line 525
    (((struct SceneResourceStateView *)(table))->levelActorCount) = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct SceneResourceStateView *)(table))->animatedInstancesResourceHandle), Cache_RequestPackSection(0, (GUEST_GET(((struct SceneResourceStateView *)(table))->sceneResources, void *)), 3, resourceKey, table, &g_sceneAnimatedInstancesLoaderEntry, &s_animatedInstancesText));
#else
#line 526
    (((struct SceneResourceStateView *)(table))->animatedInstancesResourceHandle) = Cache_RequestPackSection(0, (((struct SceneResourceStateView *)(table))->sceneResources), 3, resourceKey, table, &g_sceneAnimatedInstancesLoaderEntry, &s_animatedInstancesText);
#endif
#line 527
    Scene_CollectLevelSwitches(table);

    i = 0;
    actorIterationIndex = 15;

#if __SIZEOF_POINTER__ > 4
    actorScanCursor = ((s32)GUEST_GET_WORD((((struct SceneResourceStateView *)(table))->levelActors)));
#else
#line 532
    actorScanCursor = (s32)(((struct SceneResourceStateView *)(table))->levelActors);
#endif
#line 533
    resetCursor = &((struct SceneResourceStateView *)table)->selectionClearCursorAnchor;
    (((struct SceneResourceStateView *)(table))->selectedActorCount) = 0;
    do {
        (((struct SceneSelectedActorSlotView *)(resetCursor))->selectedActor) = 0;
        actorIterationIndex -= 1;
        resetCursor -= 4;
    } while (actorIterationIndex >= 0);

    actorIterationIndex = 0;

    if ((((struct SceneResourceStateView *)(table))->levelActorCount) > 0) {
        first_actor_kind = 14;
#if __SIZEOF_POINTER__ > 4
        selectedActorSlot = (char *)table + i * sizeof(N64cGuestPtr);
loop_81:
        if (*GUEST_GET((((struct ActorKindDefinitionPointerView *)(GUEST_PTR(actorScanCursor, void *)))->definition), char *) == first_actor_kind) {
            GUEST_SET((((struct SceneLoadedResourceView *)(selectedActorSlot))->loadedResource), GUEST_PTR(actorScanCursor, void *));
#else
#line 545
        selectedActorSlot = (void *)(i * sizeof(void *) + (u32)table);
loop_81:
        if (*(((struct ActorKindDefinitionPointerView *)((void *)actorScanCursor))->definition) == first_actor_kind) {
            (((struct SceneLoadedResourceView *)(selectedActorSlot))->loadedResource) = (void *)actorScanCursor;
#endif
#line 549
            selectedActorSlot += 4;
            i += 1;
            hasSelectedActorCapacity = i < 16;
        } else {
            hasSelectedActorCapacity = i < 16;
        }
        if (hasSelectedActorCapacity != 0) {
#if __SIZEOF_POINTER__ > 4
            actorScanCursor = GUEST_WORD(s32, NEXT_SCENE_ACTOR(GUEST_PTR(actorScanCursor, void *)));
#else
#line 556
            actorScanCursor = (s32)NEXT_SCENE_ACTOR((void *)actorScanCursor);
#endif
#line 557
            actorIterationIndex += 1;
            if (actorIterationIndex < (((struct SceneResourceStateView *)(table))->levelActorCount)) {
                goto loop_81;
            }
        }
    }

    actorIndex = 3;
#if __SIZEOF_POINTER__ > 4
    scene_actor_ptr = GUEST_GET((((struct SceneResourceStateView *)(table))->levelActors), struct ScenePlayerResourceView *);
#else
#line 565
    scene_actor_ptr = (((struct SceneResourceStateView *)(table))->levelActors);
#endif
#line 566
    actor_type3 = 3;
    actor_kind_bd7 = 3031;
#if __SIZEOF_POINTER__ > 4
    primarySlotByteOffset = 3 * sizeof(N64cGuestPtr);
#else
#line 569
    primarySlotByteOffset = 3 * sizeof(void *);
#endif

    (((struct SceneResourceStateView *)(table))->selectedActorCount) = i;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_sceneSpecialActorTables.primary.kindBd7, 0);
#else
#line 571
    g_sceneSpecialActorTables.primary.kindBd7 = 0;
#endif
#line 572
    do {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(*(N64cGuestPtr *)((char *)g_sceneSpecialActorTables.primary.actors + primarySlotByteOffset), 0);
#else
#line 573
        *(void **)((char *)g_sceneSpecialActorTables.primary.actors + primarySlotByteOffset) = 0;
#endif
        actorIndex -= 1;
#if __SIZEOF_POINTER__ > 4
        primarySlotByteOffset -= sizeof(N64cGuestPtr);
#else
#line 575
        primarySlotByteOffset -= sizeof(void *);
#endif
    } while (actorIndex >= 0);
    actorIndex = 0;
    if ((((struct SceneResourceStateView *)(table))->levelActorCount) > 0) {
        kind_actor = 10;
        kind_654 = 1620;
        kind_653 = 1619;
        kind_655 = 1621;
        kind_656 = 1622;
        primaryActorKind = &((struct SceneActorKindView *)scene_actor_ptr)->kind;
loop_89:
#if __SIZEOF_POINTER__ > 4
        primaryActorDefinition = GUEST_GET(((struct Shared_SceneActorPrefix *)primaryActorKind)[-1].definition, struct SceneActorDefinitionKindView *);
#else
#line 586
        primaryActorDefinition = ((struct Shared_SceneActorPrefix *)primaryActorKind)[-1].definition;
#endif
#line 587
        primaryDefinitionType = primaryActorDefinition->kind;
        if (primaryDefinitionType == actor_type3) {
            if (Scene_GetModelIdAtIndex(&g_world, primaryActorDefinition->flags) != actor_kind_bd7) {
                goto block_108;
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_sceneSpecialActorTables.primary.kindBd7, scene_actor_ptr);
#else
#line 592
            g_sceneSpecialActorTables.primary.kindBd7 = scene_actor_ptr;
#endif
#line 593
            goto block_109;
        } else {
            if (primaryDefinitionType == kind_actor) {
                kind = primaryActorKind->kind;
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
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneSpecialActorTables.primary.actors[0], scene_actor_ptr);
#else
#line 614
                g_sceneSpecialActorTables.primary.actors[0] = scene_actor_ptr;
#endif
#line 615
                goto block_108;
actor_kind_654:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneSpecialActorTables.primary.actors[1], scene_actor_ptr);
#else
#line 617
                g_sceneSpecialActorTables.primary.actors[1] = scene_actor_ptr;
#endif
#line 618
                goto block_108;
actor_kind_655:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneSpecialActorTables.primary.actors[2], scene_actor_ptr);
#else
#line 620
                g_sceneSpecialActorTables.primary.actors[2] = scene_actor_ptr;
#endif
#line 621
                goto block_108;
actor_kind_656:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneSpecialActorTables.primary.actors[3], scene_actor_ptr);
#else
#line 623
                g_sceneSpecialActorTables.primary.actors[3] = scene_actor_ptr;
#endif
#line 624
            }
block_108:
            primaryActorKind = NEXT_SCENE_ACTOR(primaryActorKind);
            scene_actor_ptr = NEXT_SCENE_ACTOR(scene_actor_ptr);
            actorIndex += 1;
            if (actorIndex >= (((struct SceneResourceStateView *)(table))->levelActorCount)) {
                goto block_109;
            }
            goto loop_89;
        }
    } else {
block_109:
        j = 0;
    }

    actorScanCursor = 9;
#if __SIZEOF_POINTER__ > 4
    secondaryActor = GUEST_GET((((struct SceneResourceStateView *)(table))->levelActors), void *);
#else
#line 640
    secondaryActor = (((struct SceneResourceStateView *)(table))->levelActors);
#endif
#line 641
#if __SIZEOF_POINTER__ > 4
    secondarySlotByteOffset = 9 * sizeof(N64cGuestPtr);
#else
#line 641
    secondarySlotByteOffset = 9 * sizeof(void *);
#endif

#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_sceneSpecialActorTables.kindBd6, 0);
#else
#line 643
    g_sceneSpecialActorTables.kindBd6 = 0;
#endif
#line 644
    do {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(*(N64cGuestPtr *)((char *)g_sceneSpecialActorTables.kind64e + secondarySlotByteOffset), 0);
#else
#line 645
        *(void **)((char *)g_sceneSpecialActorTables.kind64e + secondarySlotByteOffset) = 0;
#endif
        actorScanCursor -= 1;
#if __SIZEOF_POINTER__ > 4
        secondarySlotByteOffset -= sizeof(N64cGuestPtr);
#else
#line 647
        secondarySlotByteOffset -= sizeof(void *);
#endif
    } while (actorScanCursor >= 0);
    actorScanCursor = 0;
    if ((((struct SceneResourceStateView *)(table))->levelActorCount) > 0) {
        second_type3 = 3;
        second_kind_bd6 = 3030;
        second_type10 = 10;
        second_kind_64e = 1614;
        secondaryActorKind = &((struct SceneActorKindView *)secondaryActor)->kind;
loop_114:
#if __SIZEOF_POINTER__ > 4
        secondaryActorDefinition = GUEST_GET(((struct Shared_SceneActorPrefix *)secondaryActorKind)[-1].definition, struct SceneActorDefinitionKindView *);
#else
#line 657
        secondaryActorDefinition = ((struct Shared_SceneActorPrefix *)secondaryActorKind)[-1].definition;
#endif
#line 658
        secondaryDefinitionType = secondaryActorDefinition->kind;
        if (secondaryDefinitionType == second_type3) {
            if (secondaryActorDefinition->flags == second_kind_bd6) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneSpecialActorTables.kindBd6, secondaryActor);
#else
#line 661
                g_sceneSpecialActorTables.kindBd6 = secondaryActor;
#endif
#line 662
            }
        } else if (secondaryDefinitionType == second_type10) {
            if (secondaryActorKind->kind == second_kind_64e) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneSpecialActorTables.kind64e[j], secondaryActor);
#else
#line 665
                g_sceneSpecialActorTables.kind64e[j] = secondaryActor;
#endif
#line 666
                j += 1;
            }
        }
        hasSecondaryActorCapacity = j < 10;
        if (hasSecondaryActorCapacity != 0) {
            secondaryActorKind = NEXT_SCENE_ACTOR(secondaryActorKind);
            secondaryActor = NEXT_SCENE_ACTOR(secondaryActor);
            actorScanCursor += 1;
            if (actorScanCursor >= (((struct SceneResourceStateView *)(table))->levelActorCount)) {
                goto block_122;
            }
            goto loop_114;
        }
    } else {
block_122:
        g_gameSettings.counters.m_nFragTagSkin = XPlus_NextRandomInteger() % 3;
    }
    (((struct SceneResourceStateView *)(table))->loadStage) = 2;
    Scene_UpdatePendingObjects(table);
    actorCount = (((struct SceneResourceStateView *)(table))->levelActorCount);
    actorIndex = (((struct SceneResourceStateView *)(table))->levelActorCursor);
    (((struct SceneResourceStateView *)(table))->loadStage) = 3;
    if (actorIndex < actorCount) {
        actorByteOffset = actorIndex * sizeof(struct Shared_SceneActorStride);
        do {
            actorIndex += 1;
#if __SIZEOF_POINTER__ > 4
            Gobjinst_DispatchActorTypeUpdate(GUEST_GET((((struct SceneResourceStateView *)(table))->levelActors), void *)+ actorByteOffset);
#else
#line 692
            Gobjinst_DispatchActorTypeUpdate((((struct SceneResourceStateView *)(table))->levelActors) + actorByteOffset);
#endif
#line 693
            actorByteOffset += sizeof(struct Shared_SceneActorStride);
        } while (actorIndex < actorCount);
    }
#if __SIZEOF_POINTER__ > 4
    playerActor = GUEST_GET(g_transientPlayerList.actorList, struct ScenePlayerResourceView *);
#else
#line 696
    playerActor = g_transientPlayerList.actorList;
#endif
#line 697
    if (playerActor != 0) {

        levelActor = playerActor;
        do {
            Gobjinst_DispatchActorTypeUpdate(levelActor);
            Gobjinst_DispatchActorTypeUpdate(NEXT_SCENE_ACTOR(levelActor));
#if __SIZEOF_POINTER__ > 4
            ((GUEST_GET((((struct ScenePlayerNavigationLinkView *)(playerActor))->navigationRecord), struct ResourceKeyView *))->key) = Portal_FindNearestPointIndex(&((struct SceneResourceStateView *)table)->navPointSet, &((struct ScenePlayerNavigationLinkView *)playerActor)->address8);
#else
#line 703
            (((struct ResourceKeyView *)(((struct ScenePlayerNavigationLinkView *)(playerActor))->navigationRecord))->key) = Portal_FindNearestPointIndex(&((struct SceneResourceStateView *)table)->navPointSet, &((struct ScenePlayerNavigationLinkView *)playerActor)->address8);
#endif
#line 704
#if __SIZEOF_POINTER__ > 4
            playerActor = GUEST_GET((((struct ScenePlayerNavigationLinkView *)(playerActor))->nextPlayer), struct ScenePlayerResourceView *);
#else
#line 704
            playerActor = (((struct ScenePlayerNavigationLinkView *)(playerActor))->nextPlayer);
#endif
#line 705
            if (playerActor == 0) {
                break;
            }
            levelActor = playerActor;
        } while (1);
    }
    Scene_DispatchSelectedEntityKinds(table);
    actorCount = (((struct SceneResourceStateView *)(table))->levelActorCount);
    k = (((struct SceneResourceStateView *)(table))->levelActorCursor);
    if (k < actorCount) {
        finalActorByteOffset = k * sizeof(struct Shared_SceneActorStride);
        do {
            k += 1;

#if __SIZEOF_POINTER__ > 4
            levelActor = GUEST_GET((((struct SceneResourceStateView *)(table))->levelActors), void *)+ finalActorByteOffset;
#else
#line 719
            levelActor = (((struct SceneResourceStateView *)(table))->levelActors) + finalActorByteOffset;
#endif
#line 720
            Gobjinst_UpdateActorController(levelActor);
            Gobjinst_UpdateActorRootDisplacement(levelActor);
            finalActorByteOffset += sizeof(struct Shared_SceneActorStride);
        } while (k < actorCount);
    }

    count = (char *)&((struct SceneResourceStateView *)table)->navPointSet - (char *)table;
    levelActor = (char *)table + count;
    Portal_LinkNavigationObjects(levelActor);
    Portal_AssignPlatformEndpoints(levelActor);
    (((struct SceneResourceStateView *)(table))->loadStage) = 4;
    Player_RefreshActivePlayerSceneState(&g_playerViewRenderContext);
    group = &g_playerViewRenderContext.object;
    Pools_InitGroupPools(group);
    Camera_UpdateViewportLayoutAndBounds(group);
}

/* Native resident constant storage; absolute access symbols retain their addresses. */

/* SCENE_2.CPP */
/* Spawns an entity through Link_DispatchTrigger when its bit is set in the current level's placement mask and it either names no flag or its flag in the global flag table g_levelFlagTable is clear. */

extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);

void Scene_DispatchEnabledEntityTrigger(WorldSceneDispatchEnabledEntityTrigger *world, Entity *entity) {
    s32 index;
    s32 level;
    void *mask;
    unsigned char *bits;
    void *flags;
    s32 flag;
    s32 bit;

    index = entity->index;
    level = world->level;
#if __SIZEOF_POINTER__ > 4
    mask = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->levels, void *), 0), level), 2);
#else
#line 755
    mask = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->levels, 0), level), 2);
#endif
#line 756
    SetN64_GetPackSection(mask, 0);
    SetN64_GetPackSectionSize(mask, 1);
    bits = SetN64_GetPackSection(mask, 1);
    bit = 1 << (index & 7);
    if (bits[index / 8] & bit) {
        if (entity->flag != 0) {
            flag = entity->flag;
#if __SIZEOF_POINTER__ > 4
            flags = SetN64_GetPackSection(GUEST_GET(g_world.bitSections, void *), 1);
#else
#line 763
            flags = SetN64_GetPackSection(g_world.bitSections, 1);
#endif
#line 764
            SetN64_GetPackSection(flags, 0);
            if (((unsigned char *)SetN64_GetPackSection(flags, 1))[flag] != 0) {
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

/* A simple (animated, unlit-by-grid) instance as the level resource stores it. */

/* A simple instance in the game: the header's position, its flags and id, and the lighting baked from the level's
 * light volumes. */
typedef struct SimpleInstance {
    u8 header[8];
    CVector3 position;
    u8 pad14[0x19C - 0x14];
    u16 flags;
    u16 id;
    u8 pad1A0[0x1A8 - 0x1A0];
    Shared_ParticleLighting light;
    u8 pad1C0[0x1C8 - 0x1C0];
} SimpleInstance;

/* A light volume as the level resource stores it. */
typedef struct LightVolumeRecord {
    u8 data[76];
} LightVolumeRecord;

extern s32 SetN64_GetPackSize(void *table);
extern void *Cache_AllocResourceBlock(s32 pool, void *handle, s32 size);
extern void Cache_ReplaceResourceBlock(s32 pool, void *handle, void *block);

extern void Statinst_InitializePlacedProp(PlacedProp *prop, PackedPlacedPropDefinition *record, s32 owner, char *segments, f32 spacing);
extern void Statinst_InitPlacedProp(PlacedProp *prop, PlacedPropRecord *record, s32 owner, char *segments);
extern void Simple_InitSimpleInstance(SimpleInstance *instance, CROMSimpleInstance *record, s32 owner, char *segments);
extern void Lighting_DecodeBoxTransform(SceneLightVolume *volume, LightVolumeRecord *record);

#define ALIGN8(size) (((size) + 7) & ~7)

/* Whether the instance's bit is set in the current level's instance mask (section 1 of the level's bit sections).
 * The same body as Scene_TestLevelRecordStateBit; the ROM inlines it here. */
static inline s32 Engine_TestInstanceBit(Shared_World *world, SimpleInstance *instance) {
    s32 index;
    void *sections;
    s32 level;
    void *mask;
    u8 *bits;
    s32 bit;

    index = instance->id;
#if __SIZEOF_POINTER__ > 4
    sections = GUEST_GET(world->bitSections, void *);
#else
#line 823
    sections = world->bitSections;
#endif
#line 824
    level = world->level;
    mask = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(sections, 0), level), 1);
    SetN64_GetPackSection(mask, 0);
    SetN64_GetPackSectionSize(mask, 1);
    bits = SetN64_GetPackSection(mask, 1);
    bit = 1 << (index & 7);
    return (bits[index / 8] & bit) != 0;
}

/* Builds a level's placed instances into one pool block of five sections: props (efficient then static records),
 * simple instances (flagged when the level's instance mask has their bit), light volumes, and a copy of the bit set.
 * Each simple instance then takes its lighting from the volumes at half its actor height. */
void Scene_BuildPlacedInstances(Shared_World *world, void ***handle) {
    SceneLightVolume *volumeList[128];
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
    SimpleInstance *simples;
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
    void *objects;

    if (Ppdecom_UnpackResource(handle, 1) != 0) {
#if __SIZEOF_POINTER__ > 4
        source = GUEST_GET(*(N64cGuestPtr *)GUEST_GET(*(N64cGuestPtr *)handle, void *), Pack *);
#else
#line 875
        source = **handle;
#endif
#line 876
        efficientSet = SetN64_GetPackSection(source, 0);
        efficientCount = efficientSet->count;
        staticSet = SetN64_GetPackSection(source, 1);
        staticCount = staticSet->count;
        staticSize = ALIGN8((efficientCount + staticCount) * sizeof(PlacedProp) + sizeof(RecordSet));
        simpleSet = SetN64_GetPackSection(source, 2);
        simpleCount = simpleSet->count;
        simpleSize = ALIGN8(simpleCount * sizeof(SimpleInstance) + sizeof(RecordSet));
        volumeSet = SetN64_GetPackSection(source, 3);
        volumeCount = volumeSet->count;
        volumeSize = ALIGN8(volumeCount * sizeof(SceneLightVolume) + sizeof(RecordSet));
        bitSet = SetN64_GetPackSection(source, 4);
        bitSize = ALIGN8(bitSet->count * sizeof(s32) + sizeof(RecordSet));
        block = Cache_AllocResourceBlock(0, handle, staticSize + 24 + simpleSize + volumeSize + bitSize);
        if (block != 0) {
            n = 0;
            offset = 24;
#if __SIZEOF_POINTER__ > 4
            blocks = GUEST_GET(*(N64cGuestPtr *)block, Pack *);
#else
#line 893
            blocks = *block;
#endif
#line 894
            dst = (char *)blocks + offset;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            SetN64_TransposeRecords(efficientSet, dst, 1);
            SetN64_TransposeRecords(staticSet, dst, 1);
            ((RecordSet *)dst)->size = sizeof(PlacedProp);
            ((RecordSet *)dst)->count = efficientCount + staticCount;
            efficient = (PackedPlacedPropDefinition *)(efficientSet + 1);
#if __SIZEOF_POINTER__ > 4
            objects = SetN64_GetPackSection(GUEST_GET(world->modelSections, void *), 2);
#else
#line 900
            objects = SetN64_GetPackSection(world->modelSections, 2);
#endif
#line 901
            statics = (PlacedPropRecord *)(staticSet + 1);
            props = (PlacedProp *)(dst + 8);
            base = (char *)blocks;
            segments = (char *)objects + 8;
            for (i = 0; i < efficientCount; i++) {
                Statinst_InitializePlacedProp(&props[i], &efficient[i],
#if __SIZEOF_POINTER__ > 4
                                 SetN64_GetDirectoryEntry(GUEST_GET(world->indexedDirectory, int *), world->indexedBank, efficient[i].id),
#else
#line 907
                                 SetN64_GetDirectoryEntry(world->indexedDirectory, world->indexedBank, efficient[i].id),
#endif
#line 908
#if __SIZEOF_POINTER__ > 4
                                 segments, GUEST_GET(world->levelInfo, struct CROMLevel_t *)->m_GridDistance);
#else
#line 908
                                 segments, world->levelInfo->m_GridDistance);
#endif
#line 909
            }
            for (j = 0; j < staticCount; j++) {
                Statinst_InitPlacedProp(&props[j + efficientCount], &statics[j],
#if __SIZEOF_POINTER__ > 4
                                 SetN64_GetDirectoryEntry(GUEST_GET(world->indexedDirectory, int *), world->indexedBank, statics[j].id),
#else
#line 912
                                 SetN64_GetDirectoryEntry(world->indexedDirectory, world->indexedBank, statics[j].id),
#endif
#line 913
                                 segments);
            }

            offset += staticSize;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            SetN64_TransposeRecords(simpleSet, base + offset, 1);
            ((RecordSet *)(base + offset))->size = sizeof(SimpleInstance);
            ((RecordSet *)(base + offset))->count = simpleCount;
            simpleRecords = (CROMSimpleInstance *)(simpleSet + 1);
            simples = (SimpleInstance *)(base + offset + 8);
            for (k = 0; k < simpleCount; k++) {
                Simple_InitSimpleInstance(&simples[k], &simpleRecords[k],
#if __SIZEOF_POINTER__ > 4
                                 SetN64_GetDirectoryEntry(GUEST_GET(world->indexedDirectory, int *), world->indexedBank, simpleRecords[k].type),
#else
#line 926
                                 SetN64_GetDirectoryEntry(world->indexedDirectory, world->indexedBank, simpleRecords[k].type),
#endif
#line 927
                                 segments);
                if (Engine_TestInstanceBit(world, &simples[k])) {
                    simples[k].flags |= 1;
                }
            }

            offset += simpleSize;
            blocks->count = n++;
            blocks->offsets[blocks->count] = offset;
            SetN64_TransposeRecords(volumeSet, base + offset, 1);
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
            Libc_CopyBytes(base + offset, bitSet, SetN64_GetPackSize(bitSet));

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
                Scene_SampleVolumeLighting(volumeList, volumeCount, &position, &simples[k].light);
            }
        }
        Cache_ReplaceResourceBlock(0, handle, block);
    }
}

extern void Playerai_UpdatePlayerRenderResources(void *pool, void *world);
extern s32 InstHdr_CanActorReceiveInteraction(void *actor);
extern s32 InstHdr_HasEnabledMotionHooks(void *actor);
extern void Gobjinst_RotatePoseMatrixBuffers(void *actor);
extern f32 Gsky_GetDistanceTo(void *camera, CVector3 *position);
extern s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world);

typedef struct SceneVisibilitySettings {
    u32 mask;
    u8 reserved04[0x11];
    u8 local;
} SceneVisibilitySettings;

/* Whether the actor's bounding box overlaps the box. */
#define ACTOR_OVERLAPS(actor, box) ((box)->x > (actor)->bounds.min.x && \
    ((Box *)((u8 *)(box) - 12))->min.x < (actor)->bounds.max.x && \
    (box)->z > (actor)->bounds.min.z && \
    ((Box *)((u8 *)(box) - 12))->min.z < (actor)->bounds.max.z && \
    (box)->y > (actor)->bounds.min.y && \
    ((Box *)((u8 *)(box) - 12))->min.y < (actor)->bounds.max.y)

/* Per-frame visibility scan over the world's actors. Rebuilds the lists of registered, interactive, mover, flagged and
 * per-model actors from the actors that are visible this frame (inside the clip box and the camera frustum, or within
 * range for kind 14), copies each actor's visible bit into bit 15 of its flags, then culls the scene's effects. */

void Scene_UpdateActorVisibility(Shared_World *world) {
    SceneVisibilitySettings *settings;
    LevelActor *actors;
    LevelActor *actor;
    GameplayCamera *camera;
    ActorDefinitionHeader *definition;
    CVector3 *clipBox;
    CVector3 *rangeBox;
    s32 end;
    u32 mask;
    s32 i;
    s32 visible;
    s32 cull;

    settings = (SceneVisibilitySettings *)&g_playerViewRenderContext.game.sceneMask;
    mask = settings->mask;
    world->registeredCount = 0;
    world->kind1Count = 0;
    world->flaggedCount = 0;
    Playerai_UpdatePlayerRenderResources((u8 *)settings - ((char *)&((Shared_MenuData *)0)->game.sceneMask - (char *)0), world);
    camera = 0;
    if (settings->local == 0) {
#if __SIZEOF_POINTER__ > 4
        camera = GUEST_GET(*(N64cGuestPtr *)((u8 *)settings - (((char *)&((Shared_MenuData *)0)->game.sceneMask - (char *)0) - ((char *)&((Shared_MenuData *)0)->object - (char *)0) - ((char *)&((MenuMatchGlobals *)0)->cameras - (char *)0))), GameplayCamera *);
#else
#line 1016
        camera = *(GameplayCamera **)((u8 *)settings - (((char *)&((Shared_MenuData *)0)->game.sceneMask - (char *)0) - ((char *)&((Shared_MenuData *)0)->object - (char *)0) - ((char *)&((MenuMatchGlobals *)0)->cameras - (char *)0)));
#endif
    }
    cull = 0;
    if (Cinema_IsSequenceInWindow() == 0) {
        cull = world->visibilityEnabled == 0;
    }
    i = world->actorCapacity;
    end = world->actorCount;
#if __SIZEOF_POINTER__ > 4
    actors = GUEST_GET(world->actors, LevelActor *);
#else
#line 1024
    actors = (LevelActor *)world->actors;
#endif
#line 1025
    for (; i < end; i++) {
        clipBox = &g_cameraClipBounds.max;
        rangeBox = &g_cameraVolumeBounds.max;
        actor = &actors[i];
        if (!(actor->flags & 0x100)) {
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        definition = GUEST_GET(actor->definition, ActorDefinitionHeader *);
#else
#line 1032
        definition = actor->definition;
#endif
#line 1033
        visible = 0;
        if (definition->gate & mask) {
            if (cull && !(actor->flags & 2) && actor->animationChanged == 0 &&
                !(actor->flags & 0x400) && definition->kind != 3) {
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
            if (!(definition->gate & 0x200)) {
                visible = 0;
            }
        } else if (!(definition->gate & 0x100) && definition->kind != 11 && definition->kind != 14) {
            visible = 0;
        }
        if (actor->flags < 0) {
            actor->flags |= 0x8000;
        } else {
            actor->flags &= ~0x8000;
        }
        if (visible) {
            actor->flags |= 0x80000000;
            if (definition->kind == 14) {
                continue;
            }
            Gobjinst_RotatePoseMatrixBuffers(actor);
            if (InstHdr_CanActorReceiveInteraction(actor) && world->interactiveCount != 512) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->interactive[world->interactiveCount++], actor);
#else
#line 1080
                world->interactive[world->interactiveCount++] = actor;
#endif
#line 1081
            }
            if (InstHdr_HasEnabledMotionHooks(actor) && world->moverCount != 128) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->movers[world->moverCount++], actor);
#else
#line 1083
                world->movers[world->moverCount++] = actor;
#endif
#line 1084
            }
            if (world->registeredCount < 128) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->registered[world->registeredCount++], actor);
#else
#line 1086
                world->registered[world->registeredCount++] = actor;
#endif
#line 1087
            }
#if __SIZEOF_POINTER__ > 4
            if (world->kind1Count < 64 && GUEST_GET(actor->definition, struct ActorDefinitionFlagsView *)->kind == 1) {
#else
#line 1088
            if (world->kind1Count < 64 && actor->definition->kind == 1) {
#endif
#line 1089
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->kind1[world->kind1Count], actor);
#else
#line 1089
                world->kind1[world->kind1Count] = actor;
#endif
#line 1090
                /* byte 0x23E of the word actionReady holds the slot: the original's sb there sets bits 15..8 */
                actor->actionReady = (actor->actionReady & ~0xFF00) | ((u8)world->kind1Count++ << 8);
            }
            if (world->flaggedCount < 32 && (actor->flags & 2)) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->flagged[world->flaggedCount++], actor);
#else
#line 1094
                world->flagged[world->flaggedCount++] = actor;
#endif
#line 1095
            }
#if __SIZEOF_POINTER__ > 4
            if (world->kind5Count < 16 && GUEST_GET(actor->definition, struct ActorDefinitionFlagsView *)->kind == 5) {
#else
#line 1096
            if (world->kind5Count < 16 && actor->definition->kind == 5) {
#endif
#line 1097
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->kind5[world->kind5Count++], actor);
#else
#line 1097
                world->kind5[world->kind5Count++] = actor;
#endif
#line 1098
            }
            if (world->model64FCount < 32 && actor->type == 1615) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->model64F[world->model64FCount++], actor);
#else
#line 1100
                world->model64F[world->model64FCount++] = actor;
#endif
#line 1101
            }
            if (actor->type == 1613 && world->model64DCount < 4) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->model64D[world->model64DCount++], actor);
#else
#line 1103
                world->model64D[world->model64DCount++] = actor;
#endif
#line 1104
            }
        } else {
            actor->flags &= 0x7FFFFFFF;
            actor->flags &= ~0x200;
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_SCENE_SCENE_LOADLEVELRESOURCES_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_SCENE_SCENE_LOADLEVELRESOURCES_C.H"
#endif
#endif
/* end of guest layout checks */
