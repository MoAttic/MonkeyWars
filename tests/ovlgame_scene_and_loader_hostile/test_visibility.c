/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile level data against the visibility binder, the scene light, the selection helpers and the
 * scene release. The real units, the real pack reader and the real lists run. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL.H"
#include "COMMON/OBJB.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "game/g_world.h"
#include "hostile_pack.h"

#include <limits.h>

extern void Scene_LoadSceneLight(Shared_World *scene);
extern void Scene_UnpackVisibilityGeometry(uintptr_t argument,
                                           struct ResourceLoadRequest *loadRequest);
extern void Scene_FreeSceneResources(Shared_World *scene);
extern void Scene_SetSelection(void *storage, int selection, int mode);
extern void Scene_UpdatePendingObjects(Shared_World *world);

u8 g_playerModelLighting[16];
u8 g_savedPlayerModelLighting[4];
u8 g_savedSecondaryMenuByteOptions[4];
u8 g_sceneLightDirection[8];
float g_lightDirectionLength = 127.0f;
int g_geometryFogEffectEnabled;
GameSession g_gameSession;
struct Node75 *g_regionCachedEdgePolygon;
struct Node75 *g_regionCachedNormalPolygon;
void *g_cachedSurfaceNormalNode;
void *g_cachedCeilingCrossProductNode;
void *g_spawnReferenceFloorPolygon;

static Shared_World world;
static int unpack_result = 1;
static int releases, closes, frees, sounds, triggers, handle_releases;
static void *first_player;
static float scaled_by;

void Graphu64_ScaleVector(f32 *out, f32 *in, f32 scale) {
    scaled_by = scale;
    for (int i = 0; i < 3; i++) {
        out[i] = in[i] * scale;
    }
}

s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed) {
    (void)handle;
    (void)retainUncompressed;
    return unpack_result;
}

void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
    releases++;
}
void Cache_LevelClose(void *set) {
    (void)set;
    closes++;
}
void Cache_FreeMemory(void *allocation) {
    frees++;
    free(allocation);
}
void *Playerai_GetFirstPlayer(void *pool) {
    (void)pool;
    return first_player;
}
void Player_ReleaseObjectHandles(void *player) {
    (void)player;
    handle_releases++;
}
void Scene_ReleaseCachedGeometry(void *scene) {
    (void)scene;
}
void G_SoundStopAll(void) {}
void R_RigClear(void) {}
uint32_t G_SoundFlat(uint32_t cue) {
    Test_Check(cue == 540U, "the selection cue plays");
    sounds++;
    return 0;
}
void Cinema_SetPlaybackFlag(void) {}
void Cinema_ClearPlaybackFlag(void) {}
void Scene_DispatchEnabledEntityTrigger(Shared_World *scene, LevelItem *item) {
    (void)scene;
    (void)item;
    triggers++;
}

enum { LEVELS = 3, FACE_BYTES = 20 };

typedef struct Level {
    void *group, *level, *levels, *root;
} Level;

/* The bit sets of a level: root, levels, the level, its group {header, bitmap}. */
static Level make_bits(const u8 *bits, uint32_t size) {
    static const s32 header[2] = {1, 1};
    Level made;
    const Hostile_Section group[2] = {{header, 8}, {bits, size}};
    made.group = Hostile_Pack(2, group);
    const Hostile_Section level[3] = {{header, 8}, {header, 8}, Hostile_Nested(made.group)};
    made.level = Hostile_Pack(3, level);
    const Hostile_Section one = Hostile_Nested(made.level);
    const Hostile_Section levels[LEVELS] = {one, one, one};
    made.levels = Hostile_Pack(LEVELS, levels);
    const Hostile_Section root[1] = {Hostile_Nested(made.levels)};
    made.root = Hostile_Pack(1, root);
    return made;
}

static void free_bits(Level made) {
    free(made.group);
    free(made.level);
    free(made.levels);
    free(made.root);
}

static u8 face_start_flags(int i) {
    return (u8)(((unsigned)i * 7U) & 0x0FU);
}
static u8 face_hidden(int i) {
    return (u8)(i % 3 == 0);
}
static u8 face_group(int i) {
    return (u8)(i % 256);
}

static unsigned char *make_faces(int count) {
    unsigned char *chunk = calloc(1, 8U + (size_t)count * FACE_BYTES);
    Test_Check(chunk != NULL, "faces are allocated");
    for (int i = 0; i < count; i++) {
        unsigned char *face = chunk + 8 + (size_t)i * FACE_BYTES;
        face[0xE] = face_start_flags(i);
        face[0xF] = face_hidden(i);
        face[0x13] = face_group(i);
    }
    return chunk;
}

/* The bound node stays here, so a load that stops the game leaks nothing. */
static void *bound;

/* Binds a node whose two face lists claim the given counts over chunks that hold that many faces.
 */
static void bind(s32 count, s32 alternate) {
    const int held = count > 0 ? count : 0;
    const int other = alternate > 0 ? alternate : 0;
    const s32 first[2] = {0, count};
    const s32 third[2] = {0, alternate};
    unsigned char *faces = make_faces(held);
    unsigned char *more = make_faces(other);
    const Hostile_Section sections[4] = {{first, 8},
                                         {faces, 8U + (uint32_t)held * FACE_BYTES},
                                         {third, 8},
                                         {more, 8U + (uint32_t)other * FACE_BYTES}};
    free(bound);
    bound = Hostile_Pack(4, sections);
    void *payload = bound;
    void **resource = &payload;
    free(faces);
    free(more);
    Scene_UnpackVisibilityGeometry((uintptr_t)&world, (struct ResourceLoadRequest *)&resource);
}

static void check_faces(const Face *faces, int count, const u8 *bits, int size) {
    for (int i = 0; i < count; i++) {
        const int group = face_group(i);
        u8 expected = face_start_flags(i);
        if (face_hidden(i)) {
            expected &= 0xFEU;
        }
        if (group / 8 < size && (bits[group / 8] & (1U << ((unsigned)group % 8U)))) {
            expected |= 0xF0U;
        }
        Test_Check(faces[i].flags == expected, "a face takes exactly its hidden and group bits");
    }
}

static void odd_sizes(void) {
    static const int counts[] = {0, 1, 37, 419, 1337, 1999};
    static const int sizes[] = {0, 1, 31, 32};
    u8 bits[32];
    for (int i = 0; i < 32; i++) {
        bits[i] = (u8)(0x5AU ^ ((unsigned)i * 29U));
    }
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const Level made = make_bits(bits, (uint32_t)sizes[s]);
        world.bitSections = made.root;
        for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
            const int other = counts[sizeof counts / sizeof counts[0] - 1 - c];
            world.level = (s32)(c % LEVELS);
            bind(counts[c], other);
            Test_Check(world.recordCount == counts[c] && world.alternateRecordCount == other,
                       "the claimed counts are taken");
            Test_Check(world.freeLinks.count == 48 && world.activeLinks.count == 0,
                       "every link is free after a load");
            check_faces((const Face *)world.recordArray, counts[c], bits, sizes[s]);
            check_faces((const Face *)world.alternateRecordArray, other, bits, sizes[s]);
        }
        free_bits(made);
    }
}

static void hostile_headers(void) {
    const u8 bits[1] = {0xFF};
    const Level made = make_bits(bits, 1);
    world.bitSections = made.root;
    world.level = 0;

    static const s32 negative[] = {-1, -1337, INT_MIN};
    for (size_t i = 0; i < sizeof negative / sizeof negative[0]; i++) {
        bind(negative[i], negative[i]);
        Test_Check(world.recordCount == negative[i], "a negative count walks no face");
        Scene_UpdatePendingObjects(&world);
        Test_Check(triggers == 0, "a negative count dispatches nothing");
    }

    static const s32 levels[] = {-1, LEVELS, 1337, INT_MAX, INT_MIN};
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; i++) {
        world.level = levels[i];
        HOSTILE_EXPECT_FATAL(bind(1, 0), "a level past the bit sets stops the game");
    }
    world.level = 0;

    /* A group table cut down to its header has no bitmap section. */
    static const s32 header[2] = {1, 1};
    const Hostile_Section cut[1] = {{header, 8}};
    void *short_group = Hostile_Pack(1, cut);
    const Hostile_Section level[3] = {{header, 8}, {header, 8}, Hostile_Nested(short_group)};
    void *short_level = Hostile_Pack(3, level);
    const Hostile_Section one[1] = {Hostile_Nested(short_level)};
    void *short_levels = Hostile_Pack(1, one);
    const Hostile_Section root[1] = {Hostile_Nested(short_levels)};
    void *short_root = Hostile_Pack(1, root);
    world.bitSections = short_root;
    HOSTILE_EXPECT_FATAL(bind(1, 0), "a group with no bitmap stops the game");

    const Hostile_Section none[1] = {{header, 0}};
    void *empty = Hostile_Pack(0, none);
    world.bitSections = empty;
    HOSTILE_EXPECT_FATAL(bind(1, 0), "an empty bit set table stops the game");
    world.bitSections = NULL;
    HOSTILE_EXPECT_FATAL(bind(0, 1), "a missing bit set table stops the game");
    bind(0, 0);
    Test_Check(world.recordCount == 0, "no face reads no bit set");

    free(empty);
    free(short_root);
    free(short_levels);
    free(short_level);
    free(short_group);
    free_bits(made);
}

static void reload_cycles(void) {
    const u8 bits[2] = {0x02, 0x00};
    const Level made = make_bits(bits, 2);
    world.bitSections = made.root;
    world.level = 2;
    for (int i = 0; i < 984; i++) {
        bind(37, 1);
        Test_Check(world.freeLinks.count == 48, "a reload does not grow the link pool");
        check_faces((const Face *)world.recordArray, 37, bits, 2);
    }
    unpack_result = 0;
    world.recordCount = 419;
    bind(1, 1);
    Test_Check(world.recordCount == 419, "a failed unpack leaves the world");
    unpack_result = 1;
    free_bits(made);
}

static void lights(void) {
    static struct CROMLevel_t level;
    static const float lengths[] = {1.0f, 37.0f, 127.0f, 984.0f};
    world.levelInfo = &level;
    level.m_Direction[0] = -128;
    level.m_Direction[1] = -128;
    level.m_Direction[2] = -128;
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; i++) {
        g_lightDirectionLength = lengths[i];
        Scene_LoadSceneLight(&world);
        const int each = (int)(lengths[i] * 0.57735026f);
        Test_Check(world.lightDirection[0] >= -each - 1 && world.lightDirection[0] <= -each + 1,
                   "the longest direction is scaled to the length");
    }
    g_lightDirectionLength = 127.0f;
    memset(level.m_Direction, 0, sizeof level.m_Direction);
    scaled_by = -1.0f;
    Scene_LoadSceneLight(&world);
    Test_Check(scaled_by == -1.0f, "a zero direction is never divided by");
}

static void selections(void) {
    static const int modes[] = {INT_MIN, -1, 0, 1, 3, INT_MAX};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        Scene_SetSelection(&world, INT_MAX, modes[i]);
        Test_Check(world.frozen == 1 && world.selectionState == modes[i] &&
                       world.selectionValues[1] == INT_MAX,
                   "the selection is stored as given");
    }
    Scene_SetSelection(&world, 999, 2);
    Test_Check(sounds == 0, "only mode two with a real selection sounds");
    Scene_SetSelection(&world, INT_MIN, 2);
    Test_Check(sounds == 1, "mode two sounds");
}

/* A level leaves no list of its scene behind, and a second release finds none. */
static void releases_lists(void) {
    static LevelActor actor;
    g_gameSession.players->count = 0;
    G_WorldAddMover(&world, &actor);
    G_WorldAddDrawable(&world, &actor);
    *G_WorldSectorAt(&world, 0) = (WorldSector){.resource = &actor};
    world.sectorCount = world.sectorEntryCount = 1;
    for (int i = 0; i < 2; i++) {
        Scene_FreeSceneResources(&world);
        Test_Check(world.movers == NULL && world.drawables == NULL && world.sectors == NULL, "no list is left");
        Test_Check(world.moverCapacity == 0 && world.drawableCapacity == 0 && world.sectorCapacity == 0, "no room is left");
        Test_Check(world.moverCount == 0 && world.drawableCount == 0, "no mover and no drawable is counted");
        Test_Check(world.sectorCount == 0 && world.sectorEntryCount == 0, "no sector is counted");
    }
}

static void releases_twice(void) {
    static GameplayCamera cameras[4];
    static int player;
    static const s32 counts[] = {4, 1, 0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        g_gameSession.players->count = counts[i];
        g_gameSession.players->actors = counts[i] > 0 ? cameras : NULL;
        g_gameSession.players->rendering.floorPoly = &player;
        for (int c = 0; c < 4; c++) {
            cameras[c].floorPoly = &player;
        }
        first_player = i % 2 == 0 ? &player : NULL;
        memset(&world.resources, 0, sizeof world.resources);
        world.resources.levelIndexResourceHandle = &player;
        world.resources.navVisionResourceHandle = &player;
        world.resources.searchNodeStorage = malloc(1);
        world.sceneResources = NULL;
        g_spawnReferenceFloorPolygon = &player;
        releases = closes = frees = 0;
        Scene_FreeSceneResources(&world);
        Scene_FreeSceneResources(&world);
        Test_Check(releases == 2 && frees == 1 && closes == 2,
                   "a second release frees nothing again");
        Test_Check(world.resources.levelIndexResourceHandle == NULL &&
                       world.resources.searchNodeStorage == NULL &&
                       g_spawnReferenceFloorPolygon == NULL,
                   "nothing keeps a released pointer");
        Test_Check(g_gameSession.players->rendering.floorPoly == NULL, "the camera lets go");
        for (int c = 0; c < 4; c++) {
            Test_Check((cameras[c].floorPoly == NULL) == (c < counts[i]),
                       "only the counted cameras are touched");
        }
    }
    Test_Check(handle_releases == 6, "only a present player releases handles");
}

int main(void) {
    odd_sizes();
    hostile_headers();
    reload_cycles();
    lights();
    selections();
    releases_twice();
    releases_lists();
    free(bound);
    (void)puts("visibility: ok");
    return 0;
}
