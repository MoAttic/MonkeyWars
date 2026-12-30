#include <math.h>
#include <string.h>
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/HUMAN_SEAT.H"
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
#include "PORT/SPAWN_CROWD.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/WORLD.H"
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "TYPES.H"
#include "ENGINE/INSTANCE/GOBJINST_INITIALIZEPLACEDACTOR.H"
#include "particle/INSTHDR.H"
#include "WEAPONS/BARREL_GETEYEDISTANCESQUARED.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GETPACKSECTION.H"
#include "ENGINE/SCENE_GRID_AND_GEOMETRY_OPERATIONS.H"
#include "SCENE/LEVEL_SECTIONS.H"
extern void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *block);

extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 cache, void *handle, s32 size);

extern void *Scene_GetActorDefinition(void *world, s32 id);


extern s32 Scene_FindNearestPlacedObject(Shared_World *world, void *data, s32 group, void *buf);

/* Loads every still-empty cell of the level's tile grid: for each row and column whose cell
   record has no resource, fetches the cell's block through LocatePackSection and Cache_RequestResource,
   binds and spawns each object of its two object lists (0xE8- and 0x1C8-byte records) and
   releases the spawned handles and the block. */













extern void Simpinst_RegisterModelVariantResources(StaticObject *obj, void *unused);

extern void *Simpinst_RequestModelVariant(StaticObject *obj, s32 type);

extern void Statinst_RegisterGeometryResources(PlacedProp *obj);

extern void *Statinst_AcquireGeometry(PlacedProp *owner,s32 index);


extern void Cache_UnlockResource(void *, void *);


extern s32 LocatePackSection(void *, s32, s32, s32 *);

/* Runs Scene_LoadPreviewBufferA_SceneBuildplacedactors and Scene_LoadPreviewBufferB_SceneBuildplacedactors on a large state block, then clears its word at offset
   0x1B444, sets the word at 0x1B448 to 0x15 and copies g_gameSettings.unlockedLevels into the word at 0x1B44C. */


extern void Scene_LoadPreviewBufferA(Shared_World *);

extern void Scene_LoadPreviewBufferB(Shared_World *);

/* The handles of the model resources of the actors, held so none is evicted while the build uses it. One level load
   builds at a time. */
#define PLACED_ACTOR_PINS 3072 /* three handles for each of up to 1024 actors */
static void *s_placedActorPins[PLACED_ACTOR_PINS];

/* The heading of a spawn as the placed record holds it. A heading that is not finite, or far outside one turn, would
   never finish wrapping, so it faces zero. */
static s16 Scene_SpawnHeading(f32 *heading) {
    f32 angle;

    if (!isfinite(*heading) || fabsf(*heading) > 1.0e4f) {
        *heading = 0.0f;
    }
    Graphu64_WrapPeriodicValue(heading);
    angle = *heading;
    if (angle > 3.1415927f) {
        return 0x7FFF;
    }
    if (angle < -3.1415927f) {
        return -0x7FFF;
    }
    return (s16)(angle * 10430.06f);
}

/* Writes the place of a fighter of a crowded match into the record it is built from. Round robin would stand two fighters
   in one start place once they outnumber the places. */
static void start_in_crowd(LevelPlacedActorRecord *rec, const SharedPlayer *player, SpawnSeated *seated,
                           Shared_Placed *spawns, s32 nspawns) {
    const SpawnPlace place = G_SpawnStart(player, spawns, nspawns, seated);
    /* Beside a start place its floor polygon does not hold, so the movement code finds the floor. */
    rec->resource20 = place.beside ? 0xFFFF : (u16)spawns[place.start].pad12;
    rec->amount24 = Scene_SpawnHeading(&spawns[place.start].heading);
    memcpy(rec->vec4, &place.at, sizeof(CVector3));
}

/* Writes the start place of a fighter into the record it is built from. A fighter of a crowded match
   takes a free one. Any other match, and a seat that nobody plays, takes the next one in turn. */
static void seat_fighter(Shared_World *world, LevelPlacedActorRecord *rec, const Shared_PlayerSettingsRecord *slot,
                         SharedPlayer *player, SpawnSeated *seated, Shared_Placed *spawns, s32 nspawns, s32 *spawnIndex) {
    Shared_Placed extra;
    Shared_Placed *spawn = &spawns[*spawnIndex];
    s32 count = nspawns;
    /* The places all fighters share decide, not the one of a single fighter. */
    const bool crowded = slot->enabled != 0 && G_SpawnCrowded(nspawns);
    /* One computer fighter of level nine has a start place of its own. */
    if (slot->character == 12 && !Player_IsHumanSeat(player) && world->level == 9 &&
        Scene_FindPlacedObjectsByKey(world, 9, 3101, &extra, 1) != 0) {
        spawns = spawn = &extra;
        count = 1;
    }
    if (crowded) {
        start_in_crowd(rec, player, seated, spawns, count);
    } else {
        rec->resource20 = (u16)spawn->pad12;
        rec->amount24 = Scene_SpawnHeading(&spawn->heading);
        memcpy(rec->vec4, &spawn->pos, sizeof(CVector3));
        /* The turn goes over the first places alone, one for each seat. */
        if (++*spawnIndex >= nspawns || *spawnIndex >= COM_SEAT_MAX) {
            *spawnIndex = 0;
        }
    }
    world->offset.x = 0;
    world->offset.y = 0;
    world->offset.z = 0;
}

void Scene_BuildPlacedActors(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    Shared_World *world = (Shared_World *)argument;
    struct CacheResourceBlockView **handle = (struct CacheResourceBlockView **)loadRequest;
    Shared_Placed spawns[SPAWN_STARTS_MOST];
    SpawnSeated seated;
    s32 n;
    LevelActor *objects;
    void *mode;
    struct CacheResourceBlockView *block;
    s32 nspawns;
    LevelNode *node;
    LevelPlacedActorRecord *records;
    LevelBlock *hdr;
    s32 i;
    s32 peerIndex;
    s32 playerIndex;
    s32 spawnIndex;
    s32 pinCount;
    s32 *definition;
    LevelPlacedActorRecord *rec;
    LevelActor *obj;
    Shared_PlayerSettingsRecord *slot;
    LevelActor *other;
    SharedPlayer *player;
    f32 best;
    f32 dist;
    s32 packSize;

    if (Ppdecom_UnpackResource((void ***)(void *)handle, 1) != 0) {
        mode = Scene_GetModelSectionTwoRecord(world, 0);
        node = ((LevelNode *)(((struct CacheResourceBlockView *)(*(void **)handle))->data));
        /* The section holds its record size, its count and the records. The actors built from them fit one block. */
        packSize = ((struct CacheResourceBlockView *)(*(void **)handle))->second;
        if (packSize < 8 || node->count < 0 ||
            (size_t)node->count > (size_t)(packSize - 8) / sizeof(LevelPlacedActorRecord) ||
            (size_t)node->count > (size_t)(INT32_MAX - 8) / sizeof(LevelActor) ||
            (node->count > 0 && node->size != (s32)sizeof(LevelPlacedActorRecord))) {
            G_Fatal("the placed actor section of %d bytes does not hold its records", packSize);
        }
#line 106
        n = node->count;
        block = Cache_AllocResourceBlock(0, (void *)handle, (s32)((size_t)n * (sizeof(LevelActor)) + 8));
        if (block != 0) {
            TransposeRecords(node, ((void *)(block->data)), 1);
#line 110
            hdr = ((LevelBlock *)(block->data));
#line 111
            hdr->size = sizeof(LevelActor);
            hdr->count = n;
            records = node->records;
            objects = hdr->objects;
            if (world->selectionFlags == 0 && n > 0) {
                world->selectionValues[0] = Scene_FindNearestPlacedObject(world, node->records[0].vec4, world->level, &world->selectionSpawn);
                if (world->selectionValues[0] != 0) {
                    world->selectionFlags = 1;
                }
            }
            nspawns = 0;
            if (world->selectionFlags != 0) {
                nspawns = Scene_FindPlacedObjectsByKey(world, world->level, world->selectionValues[0], spawns,
                                                       SPAWN_STARTS_MOST);
            }
            ((world->actors) = (objects));
#line 127
            world->actorCount = n;
            for (i = 0; i < n; i++) {
                ((objects[i].definition) = (Scene_GetActorDefinition(world, records[i].resource22)));
#line 137
            }
            /* Every model is resident and pinned before the build asks for any of them. */
            pinCount = 0;
            for (i = 0; i < n && pinCount + 3 <= PLACED_ACTOR_PINS; i++) {
                Gobjinst_PrefetchPlacedActor(&records[i], s_placedActorPins, &pinCount);
            }
            spawnIndex = 0;
            world->actorCapacity = 0;
            for (i = 0; i < n; i++) {
                rec = &records[i];
                obj = &objects[i];
                Gobjinst_InitializePlacedActor(obj, rec, mode, i);
                definition = Scene_GetActorDefinition(world, rec->resource22);
                if (*definition != 11 && i != 0) {
                    continue;
                }
                world->actorCapacity++;
                memcpy(&g_spawnReferencePosition, rec->vec4, sizeof(CVector3));
                g_spawnReferencePosition.y += 204.79998779296875f;
                g_spawnReferenceFloorPolygon = Scene_FindFloorPolygon(world, (struct CVector3_t *)(void *)rec->vec4);
                playerIndex = 0;
                seated.count = 0;
                if (playerIndex < g_gameSession.menu->count) {
                    slot = g_gameSettings.playerSettings;
                    do {
                        player = (SharedPlayer *)&((SharedPlayer *)g_gameSession.menu->m_Players)[playerIndex];
                        if (nspawns != 0) {
                            seat_fighter(world, rec, slot, player, &seated, spawns, nspawns, &spawnIndex);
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
                ((obj->behavior.animation) = (void *)(0));
#line 203
                if (Insthdr_GetModelPropertyFlag2(obj) == 0) {
                    continue;
                }
                for (peerIndex = world->actorCapacity; peerIndex < n; peerIndex++) {
                    other = &objects[peerIndex];
                    if (((struct ActorDefinitionFlagsView *)(obj->definition))->kind == ((struct ActorDefinitionFlagsView *)(other->definition))->kind && Insthdr_GetModelPropertyFlag1(other) != 0 && obj != other) {
#line 209
                        if (((uintptr_t)(obj->behavior.animation))!= 0) {
#line 210
                            dist = Barrel_GetEyeDistanceSquared(obj, other->position0);
                            if (dist < best) {
                                ((obj->behavior.animation) = (other));
#line 213
                                best = dist;
                            }
                        } else {
                            ((obj->behavior.animation) = (other));
#line 217
                            best = Barrel_GetEyeDistanceSquared(obj, other->position0);
                        }
                    }
                }
            }
            for (i = 0; i < pinCount; i++) {
                Cache_UnlockResource(0, s_placedActorPins[i]);
            }
        }
        Cache_ReplaceResourceBlock(0, handle, block);
        world->kind1Cursor = 0;
    }
}

void Scene_InitPreview(Shared_World *world, s32 level) {
    (void)level;
    Scene_LoadPreviewBufferA(world);
    Scene_LoadPreviewBufferB(world);
    world->previewState = 0;
    world->previewTimer = 21;
    world->previewStart = g_gameSettings.unlockedLevels;
}

extern void Cache_ReleaseResource(void *, void *); /* extern */

/* Loads a selected resource into the shared buffer and releases the temporary allocation. */


/* extern */
extern s32 Control_IsSnapshotActive(void); /* extern */


extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);


void Scene_LoadPreviewBufferA(Shared_World *previewToLoad) {
    (void)previewToLoad;
    void **persistentDataResource;
    s32 bufferSize;

    if (Control_IsSnapshotActive() == 0) {
        persistentDataResource = (void **)Cache_RequestResource(0, (u32)Cache_SectionKey(Cache_RootSections(), 6), (u32)Cache_SectionKey(Cache_RootSections(), 6), (u32)Cache_SectionSize(Cache_RootSections(), 6), 0, 0, (void *)&CResource_UnpackRequest, g_loadSavePersistentData, 1);
        if (persistentDataResource == 0) {
            G_Fatal("the persistent data at %#x of %d bytes did not load", (unsigned)Cache_SectionKey(Cache_RootSections(), 6), (int)Cache_SectionSize(Cache_RootSections(), 6));
        }
        /* The section may be shorter than the buffer: the rest of the buffer is zero. */
        bufferSize = Cache_SectionSize(Cache_RootSections(), 6);
        if (bufferSize < 0 || bufferSize > 22528) {
            bufferSize = 22528;
        }
        memcpy(&g_worldSnapshotNoteData, ((const void *)(*persistentDataResource)), (size_t)bufferSize);
        memset(&g_worldSnapshotNoteData + bufferSize, 0, (size_t)(22528 - bufferSize));
#line 332
        Cache_ReleaseResource(0, (void *)persistentDataResource);
    }
}
