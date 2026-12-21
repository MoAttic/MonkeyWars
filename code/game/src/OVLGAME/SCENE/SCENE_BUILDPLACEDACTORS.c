#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/STORAGE_VIEW.H"
#include "n64c_guest_os.h"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/OBJB.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/LEVEL_SPAWN.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/WORLD.H"
#include "COMMON/PROPGEOMETRY.H"
#include "TYPES.H"
#include "ENGINE/INSTANCE/GOBJINST_INITIALIZEPLACEDACTOR.H"
#include "particle/INSTHDR.H"
#include "WEAPONS/BARREL_GETEYEDISTANCESQUARED.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "ENGINE/SCENE_GRID_AND_GEOMETRY_OPERATIONS.H"
extern void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *block);

extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 cache, void *handle, s32 size);

extern void *Scene_GetActorDefinition(void *world, s32 id);


extern s32 Scene_FindNearestPlacedObject(Shared_World *world, void *data, s32 group, void *buf);

/* Loads every still-empty cell of the level's tile grid: for each row and column whose cell
   record has no resource, fetches the cell's block through LocatePackSection and Cache_RequestResource,
   binds and spawns each object of its two object lists (0xE8- and 0x1C8-byte records) and
   releases the spawned handles and the block. */













extern void Simpinst_RegisterModelVariantResources(ObjB *obj, s32 unused);

extern void *Simpinst_RequestModelVariant(ObjB *obj, s32 type);

extern void Statinst_RegisterGeometryResources(ObjA *obj);

extern void *Statinst_AcquireGeometry(PlacedProp *owner,s32 index);


extern void Cache_UnlockResource(void *, void *);

extern void Geometry_UnlockMaterialResources(void *handle);


extern s32 LocatePackSection(void *, s32, s32, s32 *);

/* Runs Scene_LoadPreviewBufferA_SceneBuildplacedactors and Scene_LoadPreviewBufferB_SceneBuildplacedactors on a large state block, then clears its word at offset
   0x1B444, sets the word at 0x1B448 to 0x15 and copies g_menuOptionAvailabilityFlags into the word at 0x1B44C. */

extern unsigned char g_menuOptionAvailabilityFlags[];
#define g_menuOptionAvailabilityFlags STORAGE_VIEW(g_menuOptionAvailabilityFlags, struct MemoryUsageStats)

extern void Scene_LoadPreviewBufferA(SceneLoadResourcesView *);

extern void Scene_LoadPreviewBufferB(SceneLoadResourcesView *);

/* The state of the placed actor build between its runs. One level load builds at a time. The pins are the handles of the
   model resources of the actors, held so none is evicted before the build uses it. The old pins are the ones of the run
   before, released once the new run has its own. */
#define PLACED_ACTOR_PINS 3072 /* three handles for each of up to 1024 actors */
typedef struct PlacedActorBuild {
    s32 active;
    s32 mode;
    s32 n;
    s32 nspawns;
    struct CacheResourceBlockView *block;
    LevelPlacedActorRecord *records;
    LevelActor *objects;
    Shared_Placed spawns[8];
    void **pins;
    s32 pinCount;
    void **oldPins;
    s32 oldPinCount;
    void *pinStore[2][PLACED_ACTOR_PINS];
} PlacedActorBuild;
static PlacedActorBuild s_placedActorBuild;

static void Scene_UnlockPins(void **pins, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        Cache_UnlockResource(0, pins[i]);
    }
}

static void Scene_ReleasePlacedActorPins(PlacedActorBuild *build) {
    Scene_UnlockPins(build->pins, build->pinCount);
    Scene_UnlockPins(build->oldPins, build->oldPinCount);
    build->pinCount = 0;
    build->oldPinCount = 0;
}

/* Asks for the model resources of every actor. Returns 1 when the build has to wait: a resource was not resident, its read
   was issued, and the run is parked until a read lands. Returns 0 when every resource is held and the build can go on. */
static s32 Scene_PrefetchPlacedActorModels(PlacedActorBuild *build) {
    s32 i;
    s32 restart;
    void **swap;
    s32 previous;

    if (build->pins == 0) {
        build->pins = build->pinStore[0];
        build->oldPins = build->pinStore[1];
    }
    /* This run's pins replace the last run's, which are released once this run holds its own. */
    Scene_UnlockPins(build->oldPins, build->oldPinCount);
    swap = build->oldPins;
    build->oldPins = build->pins;
    build->oldPinCount = build->pinCount;
    build->pins = swap;
    build->pinCount = 0;
    previous = Sys_TaskAsync(1);
    for (i = 0; i < build->n && build->pinCount + 3 <= PLACED_ACTOR_PINS; i++) {
        Gobjinst_PrefetchPlacedActor(&build->records[i], build->pins, &build->pinCount);
    }
    Sys_TaskAsync(previous);
    restart = Sys_TaskTakeMisses() != 0;
    if (restart) {
        Sys_TaskRestart();
    }
    return restart;
}

void Scene_BuildPlacedActors(Shared_World *world, struct CacheResourceBlockView **handle) {
    PlacedActorBuild *build = &s_placedActorBuild;
    Shared_Placed *spawns = build->spawns;
    Shared_Placed extra;
    s32 n;
    LevelActor *objects;
    s32 mode;
    struct CacheResourceBlockView *block;
    s32 nspawns;
    LevelNode *node = 0;
    LevelPlacedActorRecord *records;
    LevelBlock *hdr;
    s32 i;
    s32 peerIndex;
    s32 playerIndex;
    s32 spawnIndex;
    s32 specialSet;
    s32 *definition;
    LevelPlacedActorRecord *rec;
    LevelPlacedActorRecord *recWalk;
    LevelActor *objWalk;
    Shared_PlayerSettingsRecord *slot;
    s16 value;
    LevelActor *obj;
    LevelActor *other;
    SharedPlayer *player;
    Shared_Placed *spawn;
    f32 angle;
    f32 best;
    f32 dist;

    /* This decoder runs as a restartable state machine. The first run unpacks the resource and builds the block, then asks for
       the model resources of every actor and returns if any is not resident. It runs again from the saved state when a read
       lands, and builds the actors once all are, so no request inside the build waits. */
    if (build->active != 0 || Ppdecom_UnpackResource(handle, 1) != 0) {
        if (build->active != 0) {
            mode = build->mode;
            n = build->n;
            block = build->block;
            nspawns = build->nspawns;
            records = build->records;
            objects = build->objects;
        } else {
        mode = Scene_GetModelSectionTwoRecord(world, 0);
        node = ((LevelNode *)(((struct CacheResourceBlockView *)(*(void **)handle))->data));
#line 106
        n = node->count;
        block = Cache_AllocResourceBlock(0, handle, n * (sizeof(LevelActor)) + 8);
        }
        if (block != 0) {
          if (build->active == 0) {
            TransposeRecords(node, ((void *)(block->data)), 1);
#line 110
            hdr = ((LevelBlock *)(block->data));
#line 111
            hdr->size = sizeof(LevelActor);
            hdr->count = n;
            records = node->records;
            objects = hdr->objects;
            if (world->selectionFlags == 0) {
                world->selectionValues[0] = Scene_FindNearestPlacedObject(world, node->records[0].vec4, world->level, &world->selectionSpawn);
                if (world->selectionValues[0] != 0) {
                    world->selectionFlags = 1;
                }
            }
            spawnIndex = 0;
            nspawns = 0;
            if (world->selectionFlags != 0) {
                nspawns = Scene_FindPlacedObjectsByKey(world, world->level, world->selectionValues[0], spawns, 8);
            }
            ((world->actors) = (objects));
#line 127
            world->actorCount = n;
            i = 0;
            if (i < n) {
                objWalk = objects;
                recWalk = records;
                while (i < n) {
                    rec = recWalk;
                    obj = objWalk;
                    i++;
                    ((obj->definition) = (Scene_GetActorDefinition(world, rec->resource22)));
#line 137
                    objWalk = obj + 1;
                    recWalk = rec + 1;
                }
            }
            build->mode = mode;
            build->n = n;
            build->block = block;
            build->nspawns = nspawns;
            build->records = records;
            build->objects = objects;
            build->pinCount = 0;
            build->oldPinCount = 0;
            build->active = 1;
          }
            if (Scene_PrefetchPlacedActorModels(build) != 0) {
                return;
            }
            spawnIndex = 0;
            world->actorCapacity = 0;
            for (i = 0; i < n; i++) {
                rec = &records[i];
                obj = &objects[i];
                specialSet = 3101;
                Gobjinst_InitializePlacedActor(obj, rec, mode, i);
                definition = Scene_GetActorDefinition(world, rec->resource22);
                if (*definition != 11 && i != 0) {
                    continue;
                }
                world->actorCapacity++;
                memcpy(&g_spawnReferencePosition, rec->vec4, sizeof(CVector3));
                g_spawnReferencePosition.y += 204.79998779296875f;
                g_spawnReferenceFloorPolygon = Scene_FindFloorPolygon(world, rec->vec4);
                playerIndex = 0;
                if (playerIndex < g_gameSession.menu->count) {
                    slot = g_gameSettings.playerSettings;
                    do {
                        player = (SharedPlayer *)&((Shared_ActorView *)g_gameSession.menu->m_Players)[playerIndex];
                        if (nspawns != 0) {
                            if (slot->character == 12 && ((Shared_ActorView *)player)->remote != 0 && world->level == 9) {
                                Scene_FindPlacedObjectsByKey(world, 9, specialSet, &extra, 1);
                                spawn = &extra;
                            } else {
                                spawn = &spawns[spawnIndex];
                            }
                            rec->resource20 = (u16)spawn->pad12;
                            Graphu64_WrapPeriodicValue(&spawn->heading);
                            angle = spawn->heading;
                            if (!(angle > 3.1415927f)) {
                                if (!(angle < -3.1415927f)) {
                                    if (!(angle > 3.1415927f)) {
                                        value = angle * 10430.06f;
                                    } else {
                                        value = 0x7FFF;
                                    }
                                } else {
                                    value = -0x7FFF;
                                }
                            } else {
                                value = 0x7FFF;
                            }
                            rec->amount24 = value;
                            memcpy(rec->vec4, &spawn->pos, sizeof(CVector3));
                            world->offset.x = 0;
                            world->offset.y = 0;
                            world->offset.z = 0;
                            spawnIndex++;
                            if (spawnIndex >= nspawns) {
                                spawnIndex = 0;
                            }
                        }
                        Player_InitActorParts(player, rec, mode, i);
                        slot++;
                        playerIndex++;
                    } while (playerIndex < g_gameSession.menu->count);
                }
            }
            for (i = world->actorCapacity; i < n; i++) {
                obj = &objects[i];
                best = 3.4028235e38f;
                ((obj->controller) = (void *)(0));
#line 203
                if (Insthdr_GetModelPropertyFlag2(obj) == 0) {
                    continue;
                }
                for (peerIndex = world->actorCapacity; peerIndex < n; peerIndex++) {
                    other = &objects[peerIndex];
                    if (((struct ActorDefinitionFlagsView *)(obj->definition))->kind == ((struct ActorDefinitionFlagsView *)(other->definition))->kind && Insthdr_GetModelPropertyFlag1(other) != 0 && obj != other) {
#line 209
                        if (((uintptr_t)(obj->controller))!= 0) {
#line 210
                            dist = Barrel_GetEyeDistanceSquared(obj, other->position0);
                            if (dist < best) {
                                ((obj->controller) = (other));
#line 213
                                best = dist;
                            }
                        } else {
                            ((obj->controller) = (other));
#line 217
                            best = Barrel_GetEyeDistanceSquared(obj, other->position0);
                        }
                    }
                }
            }
            Scene_ReleasePlacedActorPins(build);
            build->active = 0;
        }
        Cache_ReplaceResourceBlock(0, handle, block);
        world->kind1Cursor = 0;
    }
}

void Scene_LoadGridCells(SceneGridCellLoadView *level) {
    s32 size;
    s32 width;
    s32 row;
    s32 lastCol;
    s32 lastRow;
    s32 rows;
    DraftStreamCell *cells;
    DraftStreamCell *cell;
    s32 col;
    s32 firstCol;
    s32 key;
    void **block;
    void *node;
    ResourceManagerState *list;
    s32 i;
    s32 n;
    s32 m;
    ObjA *a;
    ObjA *objsA;
    ObjB *objsB;
    ObjB *b;
    void *handle;

    width = ((ResourceManagerState *) GetPackSection(((void *)(level->grid)), 0))->count;
#line 253
    row = 0;
    rows = ((ResourceManagerState *) GetPackSection(((void *)(level->grid)), 2))->count;
#line 255
    cells = (DraftStreamCell *) ((ResourceManagerState *) GetPackSection(((void *)(level->grid)), 4) + 1);
#line 256
    lastRow = rows - 1;
    lastCol = width - 1;
    /* scan every cell: columns firstCol..lastCol of each row */
    firstCol = 0;
    for (; row <= lastRow; row++) {
        for (col = firstCol; col <= lastCol; col++) {
            cell = &cells[col + row * width];
            if (cell->occupied != 0) {
                continue;
            }
            key = LocatePackSection(((void *)(level->file)), level->key, col + row * width, &size);
            block = Cache_RequestResource(0, key, key, size, 4, (uintptr_t)level, Scene_BuildPlacedInstances, s_gridSectionText, 1);
#line 268
            if (block == 0) {
                continue;
            }
            node = ((void *)(*(void **)block));
#line 273
            if (*(s32 *) node != 0) {
                list = GetPackSection(node, 0);
                n = list->count;
                objsA = (ObjA *) (list + 1);
                for (i = 0; i < n; i++) {
                    a = &objsA[i];
                    ((a->block) = (block));
#line 279
                    Statinst_RegisterGeometryResources(a);
                    handle = Statinst_AcquireGeometry(a, a->type);
                    if (handle != 0) {
                        Geometry_UnlockMaterialResources(handle);
                        Cache_UnlockResource(0, handle);
                    }
                }
                list = GetPackSection(node, 1);
                m = list->count;
                objsB = (ObjB *) (list + 1);
                for (i = 0; i < m; i++) {
                    b = &objsB[i];
                    ((b->block) = (block));
#line 292
                    Simpinst_RegisterModelVariantResources(b, 0);
                    handle = Simpinst_RequestModelVariant(b, b->type);
                    if (handle != 0) {
                        Geometry_UnlockMaterialResources(handle);
                        Cache_UnlockResource(0, handle);
                    }
                }
            }
            Cache_UnlockResource(0, block);
        }
    }
}

void Scene_InitPreview(Shared_World *world, s32 level) {
    Scene_LoadPreviewBufferA((SceneLoadResourcesView *)world);
    Scene_LoadPreviewBufferB((SceneLoadResourcesView *)world);
    world->previewState = 0;
    world->previewTimer = 21;
    world->previewStart = g_menuOptionAvailabilityFlags.value;
}

extern void Cache_ReleaseResource(void *, void *); /* extern */

/* Loads a selected resource into the shared buffer and releases the temporary allocation. */

struct ItemsPreviewStateA;

/* extern */
extern s32 Control_IsSnapshotActive(void); /* extern */


extern void CResource_UnpackRequest();

extern const char g_loadSavePersistentData[26];
#define g_loadSavePersistentData STORAGE_VIEW(g_loadSavePersistentData, char)

void Scene_LoadPreviewBufferA(SceneLoadResourcesView *previewToLoad) {
    void **persistentDataResource;
    s32 bufferSize;

    if (Control_IsSnapshotActive() == 0) {
        persistentDataResource = Cache_RequestResource(0, previewToLoad->sectionSixAddress, previewToLoad->sectionSixAddress, previewToLoad->sectionSixSize, 0, 0, &CResource_UnpackRequest, &g_loadSavePersistentData, 1);
        native_copy_bytes(&g_worldSnapshotNoteData, ((const void *)(*persistentDataResource)), 22528);
#line 332
        Cache_ReleaseResource(0, persistentDataResource);
        previewToLoad->reservedWord1 = 1;
    }
}
