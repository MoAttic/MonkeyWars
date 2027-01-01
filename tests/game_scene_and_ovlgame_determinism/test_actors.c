/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The placed actors of a level, the particle effect and object definition packs, and the objects
 * placed by key. */
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_SPAWN.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "OVLGAME/SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS.H"
#include "PORT/SPAWN_CROWD.H"
#include "qcommon/com_rng.h"
#include "qcommon/com_seat.h"
#include "spawn_crowd/walk_grid.h"
#include "stubs.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { MAX_ACTORS = 33, PLACED = 24, DEFINITIONS = 4, PLAYERS = 4, EFFECTS = 19, ENTITIES = 12 };

extern void Scene_BuildPlacedActors(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void Scene_RelocateParticleEffectData(uintptr_t world,
                                             struct ResourceLoadRequest *loadRequest);
extern void Scene_ScaleDefinitionFields(uintptr_t argument,
                                        struct ResourceLoadRequest *loadRequest);

float k_sceneDefinitionFieldScale_de;

static Shared_World s_world;
/* A crowded match is set up over a grid of walk points, and its places are kept. */
static bool s_crowd;
static CVector3 s_stood[COM_SEAT_MAX];
/* Kind 11 spawns first, then two kinds of other actors. */
static struct ActorDefinitionFlagsView s_definitions[DEFINITIONS];

void *Scene_GetActorDefinition(void *world, s32 id) {
    (void)world;
    return &s_definitions[id % DEFINITIONS];
}

void *Scene_GetModelSectionTwoRecord(void *world, s32 index) {
    (void)world;
    return (void *)(uintptr_t)(index + 7);
}

void Gobjinst_PrefetchPlacedActor(void *record, void **pins, s32 *count) {
    pins[(*count)++] = record;
}

void Gobjinst_InitializePlacedActor(LevelActor *actor, LevelPlacedActorRecord *record, s32 mode,
                                    s32 index) {
    (void)mode;
    (void)index;
    memcpy(&actor->position0, record->vec4, sizeof record->vec4);
}

void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *position) {
    (void)world;
    (void)position;
    return NULL;
}

void Graphu64_WrapPeriodicValue(f32 *value) {
    *value = remainderf(*value, 6.2831855f);
}

void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *record, void *mode,
                           s32 index) {
    if (s_crowd) {
        memcpy(&s_stood[player - (SharedPlayer *)g_gameSession.menu[0].m_Players], record->vec4, sizeof(CVector3));
    }
    Run_Offset(g_stubRun, player, g_gameSession.menu[0].m_Players,
               (size_t)g_gameSession.menu[0].count * sizeof *player);
    Run_Bytes(g_stubRun, record, sizeof *record);
    Run_Value(g_stubRun, mode != NULL);
    Run_Value(g_stubRun, index);
}

s32 Insthdr_GetModelPropertyFlag1(void *actor) {
    return ((LevelActor *)actor - (LevelActor *)s_world.actors) % 2 == 0;
}

s32 Insthdr_GetModelPropertyFlag2(void *actor) {
    return ((LevelActor *)actor - (LevelActor *)s_world.actors) % 3 != 0;
}

f32 Barrel_GetEyeDistanceSquared(void *actor, CVector3 position) {
    f32 from[3];
    f32 to[3];
    f32 sum = 0.0f;
    int i;

    memcpy(from, &((LevelActor *)actor)->position0, sizeof from);
    memcpy(to, &position, sizeof to);
    for (i = 0; i < 3; i++) {
        sum += (from[i] - to[i]) * (from[i] - to[i]);
    }
    return sum;
}

int pack_particle_sounds_repair(void *pack, size_t size, void *report, const char **why) {
    (void)pack;
    (void)report;
    (void)why;
    Run_Value(g_stubRun, (int64_t)size);
    return 0;
}

typedef struct KeySection {
    s32 tag;
    s32 count;
    s32 keys[PLACED];
} KeySection;

typedef struct PlacedSection {
    s32 tag;
    s32 count;
    Shared_Placed objects[PLACED];
} PlacedSection;

/* Sorted keys in groups of four. The last group is the one level nine gives a computer player. */
static void *placed_table(Run *run, int level) {
    static KeySection keys;
    static PlacedSection placed;
    const void *sections[2] = {&keys, &placed};
    const size_t sizes[2] = {sizeof keys, sizeof placed};
    int i;

    keys.tag = placed.tag = 0;
    keys.count = placed.count = PLACED;
    for (i = 0; i < PLACED; i++) {
        keys.keys[i] = i >= PLACED - 4 ? 3101 : 3000 + i / 4;
        placed.objects[i].pos.x = (float)((i * 131) % (run->variant.width + 1));
        placed.objects[i].pos.y = (float)i;
        placed.objects[i].pos.z = (float)((i * 71) % (run->variant.height + 1));
        /* Out of one turn, past any turn and not a number at all. */
        placed.objects[i].heading =
            i % 7 == 3 ? NAN : (i % 7 == 5 ? 1.0e9f : (float)(i - 12) * 0.9f);
        placed.objects[i].kind = (s16)level;
        placed.objects[i].pad12 = (s16)(i * 3);
    }
    /* Object zero stands for none, so it is never the nearest. */
    placed.objects[0].pos.x = 1.0e7f;
    return Run_Pack(run, 2, sections, sizes);
}

/* Fills the pool. Every seat after the first `idle` is in play. */
static void placed_actors(Run *run, int seats, int idle) {
    static LevelPlacedActorRecord records[MAX_ACTORS];
    const Variant *variant = &run->variant;
    const int count = Variant_Count(variant, MAX_ACTORS);
    const int spawners = 1 + count / 3;
    const int level = variant->height % 2 != 0 ? 4 : 9;
    const size_t stride = sizeof records[0];
    SharedPlayer *pool = Run_Alloc(run, (size_t)seats * sizeof *pool);
    s32 *node;
    u8 *planes;
    void *request;
    const LevelBlock *block;
    const LevelActor *actors;
    int i;
    int row;

    memset(records, 0, sizeof records);
    for (i = 0; i < count; i++) {
        records[i].actorId = i;
        records[i].vec4[0] = (float)((i * 37) % (variant->width + 1));
        records[i].vec4[1] = (float)(i * 2);
        records[i].vec4[2] = (float)((i * 53) % (variant->height + 1));
        records[i].resource22 = (u16)(i < spawners ? 0 : 1 + i % 2);
        records[i].amount24 = (s16)(i * 100);
        records[i].ownerIndex = (u8)i;
    }
    node = Run_Alloc(run, 8 + (size_t)count * stride);
    node[0] = (s32)stride;
    node[1] = count;
    planes = (u8 *)&node[2];
    for (i = 0; i < count; i++) {
        for (row = 0; row < (int)stride; row++) {
            planes[row * count + i] = ((const u8 *)records)[(size_t)i * stride + (size_t)row];
        }
    }

    s_definitions[0].kind = 11;
    s_definitions[1].kind = 3;
    s_definitions[2].kind = 4;
    s_definitions[3].kind = 5;
    memset(&s_world, run->poison, sizeof s_world);
    s_world.level = level;
    s_world.selectionFlags = 0;
    s_world.placedObjectTable = placed_table(run, level);
    g_gameSession.menu[0].m_Players = pool;
    g_gameSession.menu[0].count = seats;
    g_gameSession.menu[0].m_ActiveList.count = seats - idle;
    g_gameSettings.local = s_crowd;
    g_gameSettings.counters.teams = 0;
    for (i = 0; i < seats; i++) {
        g_gameSettings.playerSettings[i].enabled = i >= idle;
        pool[i].record = &g_gameSettings.playerSettings[i];
        pool[i].computerControlled = i % 2;
        g_gameSettings.playerSettings[i].character = (s8)(i == 1 ? 12 : i);
    }
    request = Run_Resource(run, node, 8 + (size_t)count * stride);
    Scene_BuildPlacedActors((uintptr_t)&s_world, request);

    block = Run_ResourceData(request);
    Run_Value(run, block->size);
    Run_Value(run, block->count);
    /* The builder leaves the records it moved spawns into in the request it was handed. */
    Run_Bytes(run, &node[2], (size_t)count * stride);
    Run_Value(run, s_world.actorCount);
    Run_Value(run, s_world.actorCapacity);
    Run_Value(run, s_world.kind1Cursor);
    Run_Value(run, s_world.selectionFlags);
    Run_Value(run, s_world.selectionValues[0]);
    if (s_world.selectionFlags != 0) {
        Run_Bytes(run, &s_world.selectionSpawn, sizeof s_world.selectionSpawn);
    }
    Run_Float(run, g_spawnReferencePosition.x);
    Run_Float(run, g_spawnReferencePosition.y);
    Run_Float(run, g_spawnReferencePosition.z);
    actors = s_world.actors;
    for (i = 0; i < count; i++) {
        Run_Offset(run, actors[i].definition, s_definitions, sizeof s_definitions);
        if (i >= s_world.actorCapacity) {
            Run_Offset(run, actors[i].behavior.animation, actors, (size_t)count * sizeof *actors);
        }
    }
}

static void particle_effects(Run *run) {
    static struct {
        s32 header;
        s32 count;
        EffectEntry entries[EFFECTS];
    } effects;
    const s32 unused = 0;
    const void *sections[3] = {&unused, &unused, &effects};
    const size_t sizes[3] = {sizeof unused, sizeof unused, sizeof effects};
    const void *models[5] = {&unused, &unused, &unused, &unused, &unused};
    const size_t modelSizes[5] = {4, 4, 4, 4, 4};
    void *pack;
    void *request;
    u8 *bytes = (u8 *)effects.entries;
    size_t i;

    const size_t entryBytes = sizeof effects.entries;

    for (i = 0; i < entryBytes; i++) {
        bytes[i] = (u8)(i * 11 + (size_t)run->variant.width);
    }
    effects.header = 1;
    effects.count = EFFECTS;
    for (i = 0; i < EFFECTS; i++) {
        /* None, a model of the directory, or one past its end. */
        effects.entries[i].rangeModeFlag = (s32)((i + (size_t)run->variant.height) % 8) - 1;
    }
    pack = Run_Pack(run, 3, sections, sizes);

    memset(&s_world, run->poison, sizeof s_world);
    s_world.indexedDirectory = (void *)Run_Pack(run, 5, models, modelSizes);
    s_world.indexedBank = run->variant.width;
    request = Run_Resource(run, pack, ((uint32_t *)pack)[4]);
    Scene_RelocateParticleEffectData((uintptr_t)&s_world, request);
    Run_Bytes(run, Run_ResourceData(request), ((uint32_t *)pack)[4]);
}

static void object_definitions(Run *run) {
    static struct Ent entities[ENTITIES];
    const void *sections[ENTITIES];
    size_t sizes[ENTITIES];
    void *pack;
    void *request;
    u8 *bytes = (u8 *)entities;
    size_t i;

    const size_t entityBytes = sizeof entities;

    for (i = 0; i < entityBytes; i++) {
        bytes[i] = (u8)(i * 7 + (size_t)run->variant.height);
    }
    for (i = 0; i < ENTITIES; i++) {
        entities[i].kind = (u32)i;
        entities[i].scaledValueA = (float)run->variant.width;
        entities[i].scaledValueF = (float)run->variant.height;
        entities[i].scaledKind11ValueB = (float)run->variant.hz;
        sections[i] = &entities[i];
        sizes[i] = sizeof entities[i];
    }
    pack = Run_Pack(run, ENTITIES, sections, sizes);
    k_sceneDefinitionFieldScale_de = 0.4f;
    request = Run_Resource(run, pack, ((uint32_t *)pack)[1 + ENTITIES]);
    Scene_ScaleDefinitionFields(0, request);
    Run_Bytes(run, Run_ResourceData(request), ((uint32_t *)pack)[1 + ENTITIES]);
}

/* Every size on the four places of one key, so most fighters of a crowded match find all of them taken. The seats that
 * nobody plays come first and take no place from the others. The level sizes share the crowd sizes out between them, and
 * each of them holds the fullest crowd. */
static void crowded_start(Run *run) {
    s_crowd = true;
    WalkGrid_Lay((CVector3){0});
    Com_RngReseed((uint64_t)run->variant.width);
    /* The floor of the grid has room for this many. */
    enum { CROWD = 33 };
    for (int fighters = PLAYERS + 1; fighters <= CROWD; fighters++) {
        if ((fighters - PLAYERS - 1) % LEVEL_SIZES != run->variant.size && fighters != CROWD) {
            continue;
        }
        memset(s_stood, 0, sizeof s_stood);
        const int idle = COM_SEAT_MAX - fighters;
        placed_actors(run, COM_SEAT_MAX, idle);
        for (int i = idle; i < COM_SEAT_MAX; i++) {
            for (int j = idle; j < i; j++) {
                const float across = hypotf(s_stood[i].x - s_stood[j].x, s_stood[i].z - s_stood[j].z);
                Test_Check(across >= SPAWN_CLEAR_ACROSS ||
                               fabsf(s_stood[i].y - s_stood[j].y) >= SPAWN_CLEAR_HEIGHT,
                           "no two fighters of a crowded match start in each other");
            }
        }
    }
    s_crowd = false;
    g_gameSettings.local = 0;
}

void Actor_Scenario(Run *run) {
    g_stubRun = run;
    placed_actors(run, PLAYERS, 0);
    crowded_start(run);
    particle_effects(run);
}

void Definitions_Scenario(Run *run) {
    g_stubRun = run;
    object_definitions(run);
}
