/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The byte writers and the open of a pack arena: its own sections byte for byte, the builders in
 * their order, the refusals and the arena in play. The arena reader and the other builders are
 * faked seams, the overlays are read by the real reader from the fixture tree. */
#include <stdlib.h>

#include "level/level_mesh.h"
#include "level/level_nav.h"
#include "level/level_things.h"
#include "level/level_zone.h"
#include "level_fixture.h"

static LevelFixture s_fixture;
static char s_order[16];
static int s_failing; /* the letter of the builder that refuses, 0 for none */
static int s_freed;

/**
 * Records that a faked builder ran and refuses when it is the failing one.
 * @param letter The letter of the builder.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int step(char letter, char *why, size_t capacity) {
    const size_t at = strlen(s_order);
    s_order[at] = letter;
    s_order[at + 1] = 0;
    if (s_failing != letter)
        return MOTECH_OK;
    CHECK(snprintf(why, capacity, "builder %c refused", letter) >= 0);
    return MOTECH_ERR_FORMAT;
}

/**
 * The catalog seam: the fixture arena alone.
 * @param level Level id.
 * @return The arena, or null.
 */
const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    return level == PACK_LEVEL_FIRST ? &s_fixture.arena : nullptr;
}

/** The hiding seam: no arena of this test is hidden. */
void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    (void)pack;
    (void)list;
    (void)id;
    (void)why;
}

/**
 * The arena reader seam: hands out the fixture files.
 * @param vfs The mounted pack.
 * @param directory The arena directory.
 * @param out Receives the files.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return The step status.
 */
int Pack_ArenaLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why,
                   size_t capacity) {
    (void)vfs;
    CHECK(strcmp(directory, FIXTURE_DIRECTORY) == 0);
    *out = s_fixture.file;
    return step('a', why, capacity);
}

/**
 * Counts the files given back.
 * @param file The files.
 */
void Pack_ArenaFree(Pack_ArenaFile *file) {
    ++s_freed;
    *file = (Pack_ArenaFile){0};
}

/**
 * The bounds seam.
 * @param vfs The mounted pack.
 * @param directory The arena directory.
 * @param low Receives the low corner.
 * @param high Receives the high corner.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return The step status.
 */
int LevelThings_Bounds(MoTechVfs *vfs, const char *directory, float low[3], float high[3],
                       char *why, size_t capacity) {
    (void)vfs;
    (void)directory;
    memcpy(low, (const float[3]){-10, -12, -10}, 3 * sizeof *low);
    memcpy(high, (const float[3]){10, 6, 10}, 3 * sizeof *high);
    return step('b', why, capacity);
}

/**
 * The mesh seam.
 * @param file The files.
 * @param out Receives no mesh.
 * @return The step status.
 */
int LevelMesh_Create(const Pack_ArenaFile *file, LevelMesh **out) {
    (void)file;
    *out = nullptr;
    char why[32];
    return step('m', why, sizeof why);
}

/**
 * The mesh seam's release.
 * @param mesh Always null.
 */
void LevelMesh_Destroy(LevelMesh *mesh) {
    (void)mesh;
}

/**
 * The zone seam: four bytes.
 * @param source The arena as the builder reads it.
 * @param collision Receives the section.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return The step status.
 */
int LevelZone_Build(const LevelSource *source, LevelBytes *collision, char *why, size_t capacity) {
    CHECK(source->rig->fog_far == 3000.0f && source->rig->underwater);
    Level_Put(collision, "zone", 4);
    return step('z', why, capacity);
}

/**
 * The actor seam: five bytes.
 * @param source The arena as the builder reads it.
 * @param actors Receives the section.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return The step status.
 */
int LevelThings_Build(const LevelSource *source, LevelBytes *actors, char *why, size_t capacity) {
    CHECK(source->high[0] == 10.0f);
    Level_Put(actors, "actor", 5);
    return step('t', why, capacity);
}

/**
 * The nav seam: three bytes a section.
 * @param source The arena as the builder reads it.
 * @param mesh The mesh.
 * @param out Receives the three sections.
 * @param nav Receives no navmesh.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return The step status.
 */
int LevelNav_Build(const LevelSource *source, const LevelMesh *mesh, LevelBytes out[3], MoTechNavMesh **nav, char *why,
                   size_t capacity) {
    *nav = nullptr;
    (void)source;
    (void)mesh;
    for (int i = 0; i < 3; ++i)
        Level_Put(&out[i], "nav", 3);
    return step('n', why, capacity);
}

/**
 * Reads a little endian word.
 * @param at Four bytes.
 * @return The word.
 */
static uint32_t word(const uint8_t *at) {
    uint32_t value;
    memcpy(&value, at, sizeof value);
    return value;
}

/**
 * Reads a float.
 * @param at Four bytes.
 * @return The float.
 */
static float real(const uint8_t *at) {
    float value;
    memcpy(&value, at, sizeof value);
    return value;
}

/**
 * Leaves, planes and directories byte for byte.
 */
static void test_writers(void) {
    static const uint8_t rows[] = {1, 2, 3, 4, 5, 6};
    LevelBytes plain = {0}, planes = {0}, directory = {0};
    Level_Leaf(&plain, rows, 2, 3, false);
    CHECK(plain.size == 14 && word(plain.data) == 2 && word(plain.data + 4) == 3 &&
          !memcmp(plain.data + 8, rows, 6));
    Level_Leaf(&planes, rows, 2, 3, true);
    CHECK(planes.size == 14 && !memcmp(planes.data + 8, (const uint8_t[]){1, 3, 5, 2, 4, 6}, 6));

    const LevelBytes children[2] = {plain, planes};
    Level_Directory(&directory, children, 2);
    CHECK(directory.size == 48 && word(directory.data) == 2);
    CHECK(word(directory.data + 4) == 16 && word(directory.data + 8) == 32 &&
          word(directory.data + 12) == 48);
    CHECK(!memcmp(directory.data + 16, plain.data, 14) && directory.data[30] == 0 &&
          directory.data[31] == 0);
    CHECK(!memcmp(directory.data + 32, planes.data, 14) && !directory.failed);

    LevelBytes empty = {0};
    Level_Directory(&empty, nullptr, 0);
    CHECK(empty.size == 8 && word(empty.data) == 0 && word(empty.data + 4) == 8);
    const LevelBytes broken = {.failed = true};
    Level_Directory(&empty, &broken, 1);
    CHECK(empty.failed);
    Level_BytesFree(&plain);
    Level_BytesFree(&planes);
    Level_BytesFree(&directory);
    Level_BytesFree(&empty);
    CHECK(!empty.data && !empty.size && !empty.failed);
}

/**
 * The sections the open writes itself.
 * @param level The arena.
 */
static void test_sections(const Level *level) {
    static const size_t sizes[LEVEL_PARTS] = {24, 4, 8, 5, 128, 88, 8, 56, 40, 3, 3, 3, 40};
    for (int i = 0; i < LEVEL_PARTS; ++i)
        CHECK(Level_Section(level, i)->size == sizes[i]);
    CHECK(!Level_Section(level, -1) && !Level_Section(level, LEVEL_PARTS));
    CHECK(Level_ArenaOf(level) == &s_fixture.arena && !Level_Mesh(level));

    /* The authentic light: ambient 0.2, 0.4, 0.6, a white light that travels down, and the fog
     * flag. */
    const uint8_t *info = Level_Section(level, LEVEL_INFO)->data;
    CHECK(info[0x0A] == 255 && info[0x0C] == 255 && info[0x0D] == 51 && info[0x0E] == 102 &&
          info[0x0F] == 153);
    CHECK(info[0x10] == 0x04 && info[0x11] == 0 && info[0x12] == 127 && info[0x13] == 0);

    const uint8_t *grid = Level_Section(level, LEVEL_GRID)->data;
    CHECK(word(grid) == 5 && real(grid + word(grid + 4) + 8) == -500.0f &&
          real(grid + word(grid + 8) + 8) == 500.0f);
    const uint8_t *cell = grid + word(grid + 20) + 8;
    CHECK(real(cell) == -500.0f && real(cell + 4) == -500.0f && real(cell + 8) == 500.0f &&
          word(cell + 16) == 0);

    /* One cell of five empty leaves. */
    const uint8_t *scene = Level_Section(level, LEVEL_SCENE)->data;
    CHECK(word(scene) == 1);
    const uint8_t *set = scene + word(scene + 4);
    CHECK(word(set) == 5 && word(set + word(set + 4)) == 28 && word(set + word(set + 4) + 4) == 0);

    CHECK(word(Level_Section(level, LEVEL_SKY)->data) == 44 &&
          word(Level_Section(level, LEVEL_SKY)->data + 4) == 0);
    CHECK(word(Level_Section(level, LEVEL_LINKS)->data) == 4);
    CHECK(!strcmp((const char *)Level_Section(level, LEVEL_TITLE)->data, "Yard"));
    const uint8_t *visibility = Level_Section(level, LEVEL_VISIBILITY)->data;
    CHECK(word(visibility) == 1 && word(visibility + 4) == 16 && word(visibility + 8) == 40);
}

/* A pack is mirrored in x on the way in: a place, a box and a triangle stand at -x and come back. */
static void test_mirror(void) {
    float units[3], metres[3], low[3], high[3], corner[3][3];
    Level_ToUnits((const float[3]){3, 1, 2}, units);
    Level_ToMetres(units, metres);
    CHECK(units[0] == -150 && units[1] == 50 && units[2] == 100 && metres[0] == 3 && metres[2] == 2);
    Level_BoxToUnits((const float[3]){1, 0, 2}, (const float[3]){4, 1, 3}, low, high);
    CHECK(low[0] == -200 && high[0] == -50 && low[2] == 100 && high[2] == 150);
    float verts[][3] = {{1, 0, 0}, {2, 0, 0}, {3, 0, 0}};
    uint32_t tris[][3] = {{0, 1, 2}};
    const Pack_CollisionMesh solid = {.verts = verts, .tris = tris, .vert_count = 3, .tri_count = 1};
    Level_TriangleToUnits(&solid, 0, corner);
    CHECK(corner[0][0] == -50 && corner[1][0] == -150 && corner[2][0] == -100);
    static R_Rig rig = {.light_count = 1, .lights = {{.position = {5, 6, 7}, .direction = {1, 0, 0}}}};
    Level_MirrorRig(PACK_LEVEL_FIRST - 1, &rig);
    CHECK(rig.lights[0].position[0] == 5 && rig.lights[0].direction[0] == 1);
    Level_MirrorRig(PACK_LEVEL_FIRST, &rig);
    CHECK(rig.lights[0].position[0] == -5 && rig.lights[0].position[2] == 7 && rig.lights[0].direction[0] == -1);
}

/**
 * The order of the builders, the arena in play and each refusal.
 * @param vfs The fixture tree.
 */
static void test_open(MoTechVfs *vfs) {
    char why[128];
    Level *level = nullptr;
    CHECK(Level_Open(vfs, PACK_LEVEL_FIRST, &level, why, sizeof why) == MOTECH_OK && level);
    CHECK(!strcmp(s_order, "abmztn"));
    if (!level)
        return;
    test_sections(level);
    CHECK(!Level_InPlay());
    Level_SetInPlay(level);
    CHECK(Level_InPlay() == level);
    Level_Close(level);
    CHECK(!Level_InPlay() && s_freed == 1);
    Level_Close(nullptr);

    CHECK(Level_Open(vfs, PACK_LEVEL_FIRST + 1, &level, why, sizeof why) == MOTECH_ERR_NOT_FOUND &&
          !level);
    for (const char *failing = "abmztn"; *failing; ++failing) {
        s_failing = (int)*failing;
        s_order[0] = 0;
        CHECK(Level_Open(vfs, PACK_LEVEL_FIRST, &level, why, sizeof why) == MOTECH_ERR_FORMAT &&
              !level);
        CHECK(s_order[strlen(s_order) - 1] == *failing);
    }
    s_failing = 0;
}

/**
 * Runs the tests.
 * @return 0 when every check held.
 */
int main(void) {
    char root[64];
    level_fixture_init(&s_fixture);
    MoTechVfs *vfs = level_fixture_mount(root, sizeof root);
    test_writers();
    test_mirror();
    test_open(vfs);
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return failures ? 1 : 0;
}
