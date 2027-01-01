/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scene loaders read sizes, counts and indices from the pack. A short or damaged section must
 * be refused, or zero filled where the game copies it into a buffer of fixed size, and never read
 * past its end. Every pack buffer here is allocated at its exact size. The real units and list run,
 * one case to a process. */
#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "TYPES.H"
#include "test_check.h"

int Runner_BotPilot(void) { return 0; }

extern void Scene_LoadPreviewBufferA(Shared_World *preview);
extern void Scene_LoadPreviewBufferB(Shared_World *state);
extern s32 Scene_FindPlacedObjectsByKey(void *scene, s32 kind, s32 key, Shared_Placed *out,
                                        s32 max);
extern s32 Scene_FindNearestPlacedObject(Shared_World *scene, f32 *position, s32 kind,
                                         Shared_Placed *out);
extern void Scene_ScaleDefinitionFields(uintptr_t argument, struct ResourceLoadRequest *load);
extern void Scene_BuildCollisionGeometry(uintptr_t argument, struct ResourceLoadRequest *load);
extern void Scene_BuildPlacedActors(uintptr_t argument, struct ResourceLoadRequest *load);
extern void Scene_LoadSceneResources(Shared_World *scene, s32 bank);

enum { NOTE_BYTES = 22528, STORAGE_BYTES = 0x5000, REFUSED = 1, ACCEPTED = 2 };

/* The globals of the units. */
uint64_t g_worldSnapshotNoteData[NOTE_BYTES / 8];
uint64_t g_sceneCollisionStorage[STORAGE_BYTES / 8];
GameSession g_gameSession;
struct Shared_Game g_gameSettings;
CVector3 g_spawnReferencePosition;
void *g_spawnReferenceFloorPolygon;
/* The crowd units name it and the floor height below. No match here is crowded. */
Shared_World g_world;
int g_defaultCameraSurfaceType;
s32 g_screenImageResourcesEnabled;
float k_sceneDefinitionFieldScale_de = 1.0f;
const char g_loadSavePersistentData[26];
const char g_gamePersistentData[21];
char g_sceneDirectoryResourceTag;
char g_objectTypesText;
char g_sceneGeometryResourceTag;
char g_sceneSectionTwelveResourceTag;
char g_sceneSectionFifteenResourceTag;
const char g_textureSetsIndex[19];
const char g_objectsIndex[14];
const char g_particleEffects[17];
const char g_binariesIndexText[15];
const char g_particleSwooshes[18];
const char g_warpDests[11];
const unsigned char g_curves[7];
const char g_rumbleLabels[21];
const char g_graphicsetType[16];
const char g_graphicsetIndex[17];
const char g_cinemasIndexText[14];
const char g_linkGroupTypes[17];
const char g_constructBlLevelDataIndex[37];
const char g_bloodlustWeaponData[22];

static jmp_buf stop;
static Shared_World world;
static CacheSectionSet root;
static void *section_node;
static struct {
    void *data;
    s32 size, refs, flags;
} source, block;
static void *handle;
static int stop_after_transpose;
/* The level data the collision build walks: every section of it is this token. */
static u8 level_token[8];

static void *exact(const void *bytes, size_t size) {
    void *copy = malloc(size);
    Test_Check(copy != NULL, "no memory");
    memcpy(copy, bytes, size);
    return copy;
}

/* A request of the pack, the way a decoder gets it: the bytes and their size. */
static struct ResourceLoadRequest *request(const void *bytes, size_t size) {
    source.data = exact(bytes, size);
    source.size = (s32)size;
    handle = &source;
    return (struct ResourceLoadRequest *)(void *)&handle;
}

static void release(void) {
    free(source.data);
    free(block.data);
    source.data = block.data = NULL;
}

void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(stop, REFUSED);
}

s32 Control_IsSnapshotActive(void) {
    return 0;
}
const CacheSectionSet *Cache_RootSections(void) {
    return &root;
}
s32 Cache_SectionKey(const CacheSectionSet *set, s32 index) {
    (void)set;
    return index;
}
s32 Cache_SectionSize(const CacheSectionSet *set, s32 index) {
    return (s32)set->size[index];
}
void *Cache_RequestResource(s32 unused, u32 key, u32 from, u32 size, u32 mode, uintptr_t owner,
                            void *tag, const char *spare, u32 direct) {
    (void)unused, (void)from, (void)size, (void)mode, (void)owner, (void)tag, (void)spare,
        (void)direct;
    section_node = root.root_data[key];
    return (void *)&section_node;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache, (void)resource;
}
void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *load) {
    (void)argument, (void)load;
}
s32 Ppdecom_UnpackResource(void *unpacked, s32 retain) {
    (void)unpacked, (void)retain;
    return 1;
}

/* A pack table is its section count, that many offsets from the table start and the total size. */
void *GetPackSection(void *table, s32 index) {
    if (table == level_token) {
        return level_token;
    }
    return (u8 *)table + ((u32 *)table)[1 + index];
}
void *GetSizedPackSection(void *table, s32 index, s32 *size) {
    const u32 *words = table;
    *size = (s32)(words[2 + index] - words[1 + index]);
    return (u8 *)table + words[1 + index];
}
s32 GetPackSectionSize(s32 *table, s32 index) {
    (void)table, (void)index;
    return 1;
}

s32 Defs_FindSortedGroupRange(u32 *keys, s32 count, u32 group, s32 *first, s32 *last) {
    (void)keys, (void)group;
    *first = 0;
    *last = count - 1;
    return count > 0;
}
f32 Graphu64_GetPointDistance(f32 *a, f32 *b) {
    (void)b;
    return a[0];
}
void Graphu64_WrapPeriodicValue(f32 *value) {
    (void)value;
}
u32 Graphu64_NextRandom(void) {
    return 0;
}

void *Cache_AllocResourceBlock(s32 cache, void *owner, s32 size) {
    (void)cache, (void)owner;
    block.data = calloc(1, (size_t)size);
    if (!block.data)
        abort();
    block.size = size;
    return &block;
}
void Cache_ReplaceResourceBlock(s32 unused, void *owner, void *replacement) {
    (void)unused, (void)owner, (void)replacement;
}
/* Reads and writes as many bytes as the real one: the dimensions and rows times columns. */
void TransposeRecords(void *from, void *to, s32 copy_back) {
    const s32 *dimensions = from;
    (void)copy_back;
    memcpy(to, from, (size_t)dimensions[0] * (size_t)dimensions[1] + 8);
    if (stop_after_transpose) {
        longjmp(stop, ACCEPTED);
    }
}
void Region_ScaleWordsToFloats(void *vertex) {
    (void)vertex;
}

typedef struct {
    u16 kind, flags, first[3], second[3];
    s32 mask;
} PackFace;
typedef union {
    struct {
        u16 kind, flags;
        void *v[3], *adj[3];
        s32 mask;
    } fields;
    s32 words[8];
} Triangle;

void Region_DecodePackedRegion(Triangle *to, PackFace *from, char *vertices, int unused,
                               char *triangles) {
    int i;
    (void)unused;
    to->fields.kind = from->kind;
    to->fields.flags = from->flags;
    to->fields.mask = from->mask;
    for (i = 0; i < 3; i++) {
        to->fields.v[i] = vertices + (size_t)from->first[i] * 16;
        to->fields.adj[i] = from->second[i] == 0xFFFF
                                ? NULL
                                : triangles + (size_t)from->second[i] * sizeof(Triangle);
    }
}
s32 Cinema_IsSequenceInWindow(void) {
    return 0;
}

/* The rest of the units' calls: linked, and either reached by no case or of no interest to one. */
int pack_particle_sounds_repair(void *pack, size_t size, void *report, const char **why) {
    (void)pack, (void)size, (void)report, (void)why;
    return 0;
}
s32 Scene_GetIndexedModelResource(void *scene, s32 type) {
    (void)scene, (void)type;
    return 0;
}
void *Scene_GetModelSectionTwoRecord(void *scene, s32 model) {
    (void)scene, (void)model;
    return NULL;
}
void *Scene_GetActorDefinition(void *scene, s32 index) {
    (void)scene, (void)index;
    return NULL;
}
void Gobjinst_PrefetchPlacedActor(void *record, void **pins, s32 *count) {
    (void)record, (void)pins, (void)count;
}
void Gobjinst_InitializePlacedActor(void *actor, void *record, s32 mode, s32 index) {
    (void)actor, (void)record, (void)mode, (void)index;
}
void *Scene_FindFloorPolygon(struct Shared_World *scene, struct CVector3_t *position) {
    (void)scene, (void)position;
    return NULL;
}
/* A level without a navigation graph. */
struct CNavData_t g_navigationGraph;
void Player_InitActorParts(void *player, void *record, s32 mode, s32 index) {
    (void)player, (void)record, (void)mode, (void)index;
}
int Insthdr_GetModelPropertyFlag1(void *actor) {
    (void)actor;
    return 0;
}
int Insthdr_GetModelPropertyFlag2(void *actor) {
    (void)actor;
    return 0;
}
f32 Barrel_GetEyeDistanceSquared(void *actor, void *position) {
    (void)actor, (void)position;
    return 0.0f;
}
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache, (void)resource;
}
void Scene_ClearSceneObjectCounts(void *scene) {
    (void)scene;
}
void Player_RefreshActivePlayerSceneState(void *players) {
    (void)players;
}
void Cache_DrainAndCompactResources(s32 heap) {
    (void)heap;
}
void *Cache_RequestWordCountedResourcePinned(s32 cache, void **out, s32 key, const void *tag) {
    (void)cache, (void)key, (void)tag;
    *out = NULL;
    return NULL;
}
void **Cache_RequestSection(const CacheSectionSet *set, s32 index, void *scene, void *decoder,
                            const void *tag) {
    static void *nodes[CACHE_SECTION_MAX];
    (void)scene, (void)decoder, (void)tag;
    nodes[index] = set->root_data[index];
    return &nodes[index];
}
/* The load passed every root table: the case ends here. */
void Menu_RequestTrackBundle(void) {
    longjmp(stop, ACCEPTED);
}
void *Cache_RequestWordCountedResource(s32 cache, void **out, s32 key, const void *tag, s32 count) {
    (void)cache, (void)out, (void)key, (void)tag, (void)count;
    return NULL;
}
void Portal_LoadCollisionTable(void *table) {
    (void)table;
}
void Scene_CopySimpleModelHeader(void *scene, void *header, s32 id) {
    (void)scene, (void)header, (void)id;
}
void Scene_LoadLevelResources(void *scene, s32 level, s32 section) {
    (void)scene, (void)level, (void)section;
}

/* The two persistent buffers. */

static void preview(int index, size_t size, void (*load)(Shared_World *), uint64_t *buffer,
                    size_t capacity) {
    const u8 *copy = (const u8 *)buffer;
    u8 *bytes = malloc(size);
    size_t i;
    Test_Check(bytes != NULL, "no memory");
    memset(bytes, 0x5A, size);
    memset(buffer, 0xEE, capacity);
    root.root_data[index] = bytes;
    root.size[index] = (uint32_t)size;
    load(&world);
    for (i = 0; i < capacity; i++) {
        Test_Check(copy[i] == (i < size ? 0x5A : 0), "the section is copied and the rest is zero");
    }
    free(bytes);
}

/* The placed object table: one key and one 20 byte object for each placed object. */

static u32 *placed_table(s32 stored, u32 keys, u32 objects) {
    const u32 key_bytes = 8 + 4 * keys, object_bytes = 8 + 20 * objects;
    const u32 total = 16 + key_bytes + object_bytes;
    u32 *words = calloc(1, total);
    s32 *section;
    Test_Check(words != NULL, "no memory");
    words[0] = 2;
    words[1] = 16;
    words[2] = 16 + key_bytes;
    words[3] = total;
    section = (s32 *)(words + 4);
    section[1] = stored;
    world.placedObjectTable = (void *)words;
    return words;
}

static void find(s32 stored, u32 keys, u32 objects, s32 found, const char *what) {
    Shared_Placed out[64];
    u32 *table = placed_table(stored, keys, objects);
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 1, out, 64) == found, what);
    free(table);
}

static void keys_short(void) {
    static const u32 table[7] = {2, 24, 28, 28, 0, 0, 0};
    Shared_Placed out[4];
    u32 *words = exact(table, sizeof(table));
    world.placedObjectTable = (void *)words;
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 1, out, 4) == 0,
               "a key section with no count holds no object");
    free(words);
}

static void nearest_count(void) {
    f32 position[3] = {0};
    Shared_Placed out;
    u32 *table = placed_table(1000, 2, 2);
    Test_Check(Scene_FindNearestPlacedObject(&world, position, 0, &out) == 0,
               "only the section's objects are searched");
    free(table);
}

/* The actor definitions: a pack table of records, the fields a kind scales inside its record. */

static int definitions(s32 count, u32 kind, size_t record) {
    const size_t total = 12 + record;
    u32 *words = calloc(1, total);
    int result;
    Test_Check(words != NULL, "no memory");
    words[0] = (u32)count;
    words[1] = 12;
    words[2] = (u32)total;
    words[3] = kind;
    result = setjmp(stop);
    if (result == 0) {
        Scene_ScaleDefinitionFields(0, request(words, total));
    }
    release();
    free(words);
    return result;
}

/* The collision mesh: a face table of 4 bytes, three vertices, the faces and a tail of 4 bytes. */

typedef struct {
    s32 vertex_columns, face_count;
    u16 vertex, neighbour;
} Mesh;

static int collision(Mesh mesh) {
    struct {
        u32 count, offset[4], total;
        /* The importer starts every section on a multiple of 8 bytes. */
        s32 first[4];
        s32 vertex_size[2];
        f32 vertices[3][4];
        s32 face_size[2];
        PackFace face;
        s32 pad;
        s32 chunk[4];
    } pack = {0};
    int result;

    pack.count = 4;
    pack.offset[0] = offsetof(__typeof__(pack), first);
    pack.offset[1] = offsetof(__typeof__(pack), vertex_size);
    pack.offset[2] = offsetof(__typeof__(pack), face_size);
    pack.offset[3] = offsetof(__typeof__(pack), chunk);
    pack.total = sizeof(pack);
    pack.first[0] = 1;
    pack.first[1] = 4;
    pack.vertex_size[0] = 16;
    pack.vertex_size[1] = mesh.vertex_columns;
    pack.face_size[0] = sizeof(PackFace);
    pack.face_size[1] = mesh.face_count;
    pack.face.first[1] = 1;
    pack.face.first[2] = mesh.vertex;
    pack.face.second[0] = mesh.neighbour;
    pack.face.second[1] = pack.face.second[2] = 0xFFFF;
    pack.chunk[0] = 1;
    pack.chunk[1] = 4;
    world.secondaryLevels = (void *)level_token;
    result = setjmp(stop);
    if (result == 0) {
        Scene_BuildCollisionGeometry((uintptr_t)&world, request(&pack, sizeof(pack)));
    }
    release();
    return result;
}

/* The placed actors: a record size, a count and that many 40 byte records. */

static int actors(s32 count) {
    s32 words[2 + 10] = {40, 0};
    int result;
    words[1] = count;
    stop_after_transpose = 1;
    result = setjmp(stop);
    if (result == 0) {
        Scene_BuildPlacedActors((uintptr_t)&world, request(words, sizeof(words)));
    }
    release();
    return result;
}

/* The scene load: the three root tables it keeps and reads in place. */

static int load(int damaged) {
    static const int tables[3] = {6, 7, 8};
    static uint64_t dummy[8];
    void *copies[3];
    int i, result;

    for (i = 0; i < CACHE_SECTION_MAX; i++) {
        root.root_data[i] = (void *)dummy;
        root.size[i] = sizeof(dummy);
    }
    for (i = 0; i < 3; i++) {
        u32 words[6] = {2, 16, 20, 24, 0, 0};
        if (tables[i] == damaged) {
            words[3] = 4096;
        }
        copies[i] = exact(words, sizeof(words));
        root.root_data[tables[i]] = copies[i];
        root.size[tables[i]] = sizeof(words);
    }
    result = setjmp(stop);
    if (result == 0) {
        Scene_LoadSceneResources(&world, 0);
    }
    for (i = 0; i < 3; i++) {
        free(copies[i]);
    }
    return result;
}

int main(int argc, char **argv) {
    const char *name = argc == 2 ? argv[1] : "";

    if (strcmp(name, "preview_a_short") == 0) {
        preview(6, 16, Scene_LoadPreviewBufferA, g_worldSnapshotNoteData, NOTE_BYTES);
    } else if (strcmp(name, "preview_fortified") == 0) {
        /* The section of the cartridge. The copy checks of Android stop one past the declared size. */
        preview(6, 4648, Scene_LoadPreviewBufferA, g_worldSnapshotNoteData, NOTE_BYTES);
        preview(7, 4648, Scene_LoadPreviewBufferB, g_sceneCollisionStorage, STORAGE_BYTES);
    } else if (strcmp(name, "preview_b_short") == 0) {
        preview(7, 16, Scene_LoadPreviewBufferB, g_sceneCollisionStorage, STORAGE_BYTES);
    } else if (strcmp(name, "preview_long") == 0) {
        preview(6, NOTE_BYTES + 64, Scene_LoadPreviewBufferA, g_worldSnapshotNoteData, NOTE_BYTES);
        preview(7, STORAGE_BYTES + 64, Scene_LoadPreviewBufferB, g_sceneCollisionStorage,
                STORAGE_BYTES);
    } else if (strcmp(name, "keys_count") == 0) {
        find(40, 2, 2, 2, "only the objects of the section are found");
        find(-5, 2, 2, 0, "a negative count holds no object");
        find(3, 3, 1, 1, "a short object section cuts the count");
    } else if (strcmp(name, "keys_short") == 0) {
        keys_short();
    } else if (strcmp(name, "nearest_count") == 0) {
        nearest_count();
    } else if (strcmp(name, "definitions_valid") == 0) {
        Test_Check(definitions(1, 1, 0x5C) == 0, "a whole kind 1 record is scaled");
        Test_Check(definitions(1, 11, 0xF4) == 0, "a whole kind 11 record is scaled");
        Test_Check(definitions(1, 3, 4) == 0, "a record that scales nothing needs its kind only");
    } else if (strcmp(name, "definitions_count") == 0) {
        Test_Check(definitions(100000, 3, 4) == REFUSED, "a count past the table is refused");
    } else if (strcmp(name, "definitions_record") == 0) {
        Test_Check(definitions(1, 11, 0x40) == REFUSED,
                   "a record shorter than its fields is refused");
        Test_Check(definitions(1, 1, 0x40) == REFUSED,
                   "a kind 1 record shorter than its fields is refused");
    } else if (strcmp(name, "collision_valid") == 0) {
        Test_Check(collision((Mesh){3, 1, 2, 0}) == 0, "a whole mesh is built");
    } else if (strcmp(name, "collision_span") == 0) {
        Test_Check(collision((Mesh){100000, 1, 2, 0}) == REFUSED,
                   "vertices past their section are refused");
    } else if (strcmp(name, "collision_faces") == 0) {
        Test_Check(collision((Mesh){3, 100000, 2, 0}) == REFUSED,
                   "faces past their section are refused");
    } else if (strcmp(name, "collision_vertex") == 0) {
        Test_Check(collision((Mesh){3, 1, 60000, 0}) == REFUSED,
                   "a face with no such vertex is refused");
    } else if (strcmp(name, "collision_neighbour") == 0) {
        Test_Check(collision((Mesh){3, 1, 2, 60000}) == REFUSED,
                   "a face with no such neighbour is refused");
    } else if (strcmp(name, "actors_valid") == 0) {
        Test_Check(actors(1) == ACCEPTED, "whole records are read");
    } else if (strcmp(name, "actors_count") == 0) {
        Test_Check(actors(100000) == REFUSED, "a count past the section is refused");
        Test_Check(actors(-1) == REFUSED, "a negative count is refused");
    } else if (strcmp(name, "load_valid") == 0) {
        Test_Check(load(0) == ACCEPTED, "whole root tables load");
    } else if (strcmp(name, "load_warp") == 0) {
        Test_Check(load(8) == REFUSED, "a cut off warp destination table is refused");
    } else if (strcmp(name, "load_bits") == 0) {
        Test_Check(load(6) == REFUSED, "a cut off level bit table is refused");
    } else if (strcmp(name, "load_levels") == 0) {
        Test_Check(load(7) == REFUSED, "a cut off secondary level table is refused");
    } else {
        Test_Check(0, "unknown case");
    }
    puts("ovlscene_preview_and_actors_fixes: ok");
    return 0;
}
