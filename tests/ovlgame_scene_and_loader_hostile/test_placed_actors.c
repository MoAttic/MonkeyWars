/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile level data against the placed actor build and the placed object searches: no records,
 * more records than the pin table holds, spawn headings that are not numbers, distances that are
 * not numbers and negative counts. The real builder, search, pack reader and lists run. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_INPUT.H"
#include "COMMON/LEVEL_SPAWN.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "TYPES.H"
#include "hostile_pack.h"

#include <limits.h>
#include <math.h>

extern void Scene_BuildPlacedActors(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern s32 Scene_FindNearestPlacedObject(Shared_World *scene, f32 *position, s32 kind,
                                         Shared_Placed *out);
extern s32 Scene_FindPlacedObjectsByKey(void *scene, s32 kind, s32 key, Shared_Placed *out,
                                        s32 max);

enum { PLAYERS = 4, SPAWN_KIND = 101, PINS = 3072, MOST = 1337 };

Shared_Game g_gameSettings;
GameSession g_gameSession;
CVector3 g_spawnReferencePosition;
void *g_spawnReferenceFloorPolygon;
/* The crowd units name it and the floor height below. No match here is crowded. */
Shared_World g_world;

static Shared_World world;
static SharedPlayer players[PLAYERS];
static s32 definition = 11;
static void *block_bytes;
static struct CacheResourceBlockView node_block, built_block;
static struct CacheResourceBlockView *replacement;
static int unpack_result = 1, refuse_block, replaced, prefetched, unlocked, initialized, parts;
static float distance_of_object = 1.0f;

s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed) {
    (void)handle;
    (void)retainUncompressed;
    return unpack_result;
}
void *Scene_GetModelSectionTwoRecord(void *scene, s32 model) {
    (void)scene;
    (void)model;
    return NULL;
}
struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 cache, void *handle, s32 size) {
    (void)cache;
    (void)handle;
    if (refuse_block) {
        return NULL;
    }
    Test_Check(size >= 8, "the block holds its header");
    block_bytes = calloc(1, (size_t)size);
    Test_Check(block_bytes != NULL, "the block is allocated");
    built_block.data = block_bytes;
    return &built_block;
}
void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle,
                                struct CacheResourceBlockView *block) {
    (void)unused;
    (void)handle;
    replacement = block;
    replaced++;
}
void *Scene_GetActorDefinition(void *scene, s32 id) {
    (void)scene;
    (void)id;
    return &definition;
}
void Gobjinst_PrefetchPlacedActor(LevelPlacedActorRecord *record, void **pins, s32 *count) {
    (void)record;
    for (int i = 0; i < 3; i++) {
        Test_Check(*count < PINS, "a pin stays inside the table");
        pins[(*count)++] = &definition;
    }
    prefetched++;
}
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    Test_Check(resource == &definition, "only a pinned resource is unlocked");
    unlocked++;
}
void Gobjinst_InitializePlacedActor(void *actor, void *record, int mode, s32 index) {
    (void)record;
    (void)mode;
    (void)index;
    ((LevelActor *)actor)->definition = &definition;
    initialized++;
}
void *Scene_FindFloorPolygon(Shared_World *scene, CVector3 *position) {
    (void)scene;
    (void)position;
    return NULL;
}
f32 Region_GetPolygonHeight(void *polygon, f32 x, f32 z) {
    (void)polygon;
    (void)x;
    (void)z;
    return 0.0f;
}
void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *record, void *mode,
                           s32 index) {
    (void)player;
    (void)record;
    (void)mode;
    (void)index;
    parts++;
}
s32 Insthdr_GetModelPropertyFlag1(void *actor) {
    (void)actor;
    return 1;
}
s32 Insthdr_GetModelPropertyFlag2(void *actor) {
    (void)actor;
    return 1;
}
f32 Barrel_GetEyeDistanceSquared(void *actor, CVector3 position) {
    (void)actor;
    (void)position;
    return NAN;
}
void Graphu64_WrapPeriodicValue(f32 *value) {
    Test_Check(isfinite(*value) && fabsf(*value) <= 1.0e4f, "only a bounded heading is wrapped");
    *value = remainderf(*value, 6.2831855f);
}
f32 Graphu64_GetPointDistance(f32 *a, f32 *b) {
    (void)a;
    (void)b;
    return distance_of_object;
}
u32 Graphu64_NextRandom(void) {
    return 0;
}

/* A placed object table of count objects of one key, with the claimed count in both headers. */
static void *placed_table(s32 claimed, int held, const Shared_Placed *objects) {
    const size_t key_size = 8U + (size_t)held * sizeof(s32);
    const size_t list_size = 8U + (size_t)held * sizeof *objects;
    unsigned char *keys = calloc(1, key_size);
    unsigned char *list = calloc(1, list_size);
    Test_Check(keys != NULL && list != NULL, "a table is allocated");
    memcpy(keys + 4, &claimed, 4);
    memcpy(list + 4, &claimed, 4);
    for (int i = 0; i < held; i++) {
        const s32 key = 100 + i;
        memcpy(keys + 8 + (size_t)i * 4, &key, 4);
        memcpy(list + 8 + (size_t)i * sizeof *objects, &objects[i], sizeof *objects);
    }
    const Hostile_Section sections[2] = {{keys, (uint32_t)key_size}, {list, (uint32_t)list_size}};
    void *table = Hostile_Pack(2, sections);
    free(keys);
    free(list);
    return table;
}

static LevelNode *make_node(s32 claimed, int held) {
    const size_t size = 8U + (size_t)held * sizeof(LevelPlacedActorRecord);
    LevelNode *node = calloc(1, size < sizeof *node ? sizeof *node : size);
    Test_Check(node != NULL, "a node is allocated");
    node->size = sizeof(LevelPlacedActorRecord);
    node->count = claimed;
    node_block.second = (int)size;
    return node;
}

/* TransposeRecords reads size times count bytes after the header and writes them back, so the node
 * holds them all. */
static void build(LevelNode *node) {
    free(block_bytes);
    block_bytes = NULL;
    node_block.data = node;
    struct CacheResourceBlockView *held = &node_block;
    prefetched = unlocked = initialized = parts = replaced = 0;
    Scene_BuildPlacedActors((uintptr_t)&world, (struct ResourceLoadRequest *)&held);
}

static void record_counts(void) {
    static const int counts[] = {0, 1, 37, 419, 1024, 1025, MOST};
    g_gameSession.menu->count = 0;
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        LevelNode *node = make_node(counts[c], counts[c]);
        world.selectionFlags = 0;
        build(node);
        const int pinned = counts[c] < PINS / 3 ? counts[c] : PINS / 3;
        Test_Check(world.actorCount == counts[c] && initialized == counts[c],
                   "every record becomes an actor");
        Test_Check(prefetched == pinned && unlocked == 3 * pinned,
                   "the pins stop at their table and are all let go");
        Test_Check(replaced == 1 && replacement == &built_block && world.kind1Cursor == 0,
                   "the block replaces the resource");
        free(node);
    }
}

static void spawn_headings(void) {
    static const float headings[] = {NAN,  INFINITY, -INFINITY,  1.0e30f,     -1.0e30f, 10001.0f,
                                     0.0f, 1.0f,     3.1415927f, -3.1415927f, 9999.0f,  -0.0f};
    for (size_t h = 0; h < sizeof headings / sizeof headings[0]; h++) {
        Shared_Placed objects[2] = {{{1, 2, 3}, 0, SPAWN_KIND, 0}, {{4, 5, 6}, 0, SPAWN_KIND, 7}};
        objects[0].heading = objects[1].heading = headings[h];
        void *table = placed_table(2, 2, objects);
        world.placedObjectTable = table;
        world.selectionFlags = 1;
        world.selectionValues[0] = 101;
        g_gameSession.menu->count = PLAYERS;
        g_gameSession.menu->m_Players = players;
        world.level = SPAWN_KIND;
        world.offset.x = world.offset.y = world.offset.z = 9;
        LevelNode *node = make_node(1, 1);
        build(node);
        Test_Check(parts == PLAYERS && world.actorCapacity == 1, "each player takes the spawn");
        Test_Check(node->records[0].resource20 == 7 && node->records[0].vec4[2] == 6.0f,
                   "the spawn of the key places the record");
        Test_Check(node->records[0].amount24 >= -0x7FFF && node->records[0].amount24 <= 0x7FFF,
                   "a heading stays a heading");
        if (!isfinite(headings[h]) || fabsf(headings[h]) > 1.0e4f) {
            Test_Check(node->records[0].amount24 == 0, "a heading that cannot wrap faces zero");
        }
        Test_Check(world.offset.x == 0 && world.offset.y == 0 && world.offset.z == 0,
                   "a spawn clears the offset");
        free(node);
        free(table);
    }
    g_gameSession.menu->count = 0;
}

static void refusals(void) {
    LevelNode *node = make_node(37, 37);
    world.selectionFlags = 1;
    world.actorCount = -5;
    refuse_block = 1;
    build(node);
    Test_Check(replaced == 1 && replacement == NULL && world.actorCount == -5,
               "a refused block builds no actor");
    refuse_block = 0;
    unpack_result = 0;
    build(node);
    Test_Check(replaced == 0 && initialized == 0, "a failed unpack builds nothing");
    unpack_result = 1;
    free(node);
    definition = 5;
    for (int i = 0; i < 37; i++) {
        node = make_node(3, 3);
        world.selectionFlags = 1;
        build(node);
        Test_Check(world.actorCount == 3 && world.actorCapacity == 1 && unlocked == 9,
                   "a reload keeps no count of the last level");
        LevelActor *actors = world.actors;
        Test_Check(actors[1].behavior.animation == (void *)&actors[2] &&
                       actors[2].behavior.animation == (void *)&actors[1],
                   "a distance that is no number still links a peer");
        free(node);
    }
    definition = 11;
}

static void searches(void) {
    Shared_Placed objects[3] = {{{0}, 0, 3, 0}, {{0}, 0, 3, 1}, {{0}, 0, 3, 2}};
    Shared_Placed out[3];
    f32 position[3] = {NAN, INFINITY, -INFINITY};
    static const s32 counts[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        void *table = placed_table(counts[i], 0, objects);
        world.placedObjectTable = table;
        Test_Check(Scene_FindNearestPlacedObject(&world, position, 3, out) == 0,
                   "an empty or negative list has no nearest");
        free(table);
    }
    void *table = placed_table(0, 0, objects);
    world.placedObjectTable = table;
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 100, out, 3) == 0, "no key matches none");
    free(table);

    table = placed_table(3, 3, objects);
    world.placedObjectTable = table;
    out[0].pad12 = -1;
    distance_of_object = NAN;
    Test_Check(Scene_FindNearestPlacedObject(&world, position, 3, out) == 0 && out[0].pad12 == -1,
               "a distance that is no number picks nothing and writes nothing");
    distance_of_object = INFINITY;
    Test_Check(Scene_FindNearestPlacedObject(&world, position, 3, out) == 0,
               "an endless distance picks nothing");
    distance_of_object = 1.0f;
    Test_Check(Scene_FindNearestPlacedObject(&world, position, 7, out) == 0, "no object of a kind");
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 102, out, INT_MAX) == 1 &&
                   out[0].pad12 == 2,
               "the last key matches its one object");
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, INT_MAX, out, 3) == 0 &&
                   Scene_FindPlacedObjectsByKey(&world, -1, -1, out, 3) == 0 &&
                   Scene_FindPlacedObjectsByKey(&world, -1, 100, out, INT_MIN) == 0,
               "keys past the table and negative room copy nothing");
    free(table);
}

int main(void) {
    void *empty = placed_table(0, 0, NULL);
    world.placedObjectTable = empty;
    record_counts();
    refusals();
    spawn_headings();
    searches();
    free(empty);
    free(block_bytes);
    (void)puts("placed_actors: ok");
    return 0;
}
