/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rows that a pack arena adds to the root world sections. The arena list and the arena reader are faked seams, the
 * virtual file system is the real one over a generated tree. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "assets/pack_additive.h"
#include "assets/pack_arena.h"
#include "level/level_build.h"
#include "level/level_root.h"
#include "motech/status.h"

static int failures;
#define CHECK(x) do { if (!(x)) { (void)fprintf(stderr, "level_root:%d: %s\n", __LINE__, #x); failures++; } } while (0)

static Pack_Arena s_yard = {.level = 64, .pack = "fixture", .id = "yard", .name = "fixture:yard",
                                  .directory = "levels/fixture/yard"};
/* An arena with no spawns.json. */
static const Pack_Arena s_pit = {.level = 65, .pack = "fixture", .id = "pit", .name = "fixture:pit",
                                 .directory = "levels/fixture/pit"};
static bool s_installed, s_broken;
static int s_hides;
static char s_reason[256];
static float s_deck[2][3] = {{-1, -0.5f, -2}, {1, 0, 2}};

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    if (s_broken && level == 65) return &s_pit;
    return s_installed && level == 64 ? &s_yard : nullptr;
}

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    CHECK(!strcmp(pack, "fixture") && list == PACK_LIST_ARENAS && id != nullptr);
    CHECK(snprintf(s_reason, sizeof s_reason, "%s", why) > 0);
    s_hides++;
}

int Pack_ArenaLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity) {
    static Pack_Lift lift = {.stops = {{0, 0, 0}, {3, 4, 0}}, .speed = 1, .rest = {2, 4}, .ridden = true, .empty = true};
    (void)vfs; (void)directory; (void)why; (void)capacity;
    lift.mesh.verts = s_deck;
    lift.mesh.vert_count = 2;
    *out = (Pack_ArenaFile){.lifts = &lift, .lift_count = 1};
    return MOTECH_OK;
}

void Pack_ArenaFree(Pack_ArenaFile *file) { *file = (Pack_ArenaFile){0}; }

static void put(const char *root, const char *relative, const void *bytes, size_t size) {
    char path[512];
    (void)snprintf(path, sizeof path, "%s/%s", root, relative);
    for (char *slash = strchr(path + strlen(root) + 1, '/'); slash; slash = strchr(slash + 1, '/')) {
        *slash = 0;
        mkdir(path, 0700);
        *slash = '/';
    }
    FILE *file = fopen(path, "wb");
    CHECK(file != nullptr);
    if (!file) return;
    (void)fwrite(bytes, 1, size, file);
    (void)fclose(file);
}

static const char k_spawns[] =
    "{\"schema\":\"motech.spawns/1\",\"bounds\":{\"low\":[-10,-3,-10],\"high\":[10,10,10]},\"starts\":["
    "{\"position\":[1,0,2],\"yaw\":0.5},{\"position\":[2,0,2],\"yaw\":0},{\"position\":[3,0,2],\"yaw\":0},"
    "{\"position\":[4,0,2],\"yaw\":0},{\"position\":[5,0,2],\"yaw\":0},{\"position\":[6,0,2],\"yaw\":0}],"
    "\"items\":[{\"kind\":\"health\",\"position\":[0,0,1],\"seconds\":10},"
    "{\"kind\":\"ammo\",\"position\":[0,0,2],\"seconds\":20},{\"kind\":\"weapon\",\"position\":[0,0,3],\"seconds\":0}],"
    "\"kill\":[{\"low\":[4,-4,4],\"high\":[6,0,6]}]}";

/* A directory of count children of one size each, with the child number in every byte. */
static void numbered(LevelBytes *out, uint32_t count, size_t size, uint32_t wide, size_t wide_size) {
    static uint8_t bytes[200][120];
    LevelBytes children[200] = {0};
    for (uint32_t i = 0; i < count; i++) {
        memset(bytes[i], (int)i, sizeof bytes[i]);
        children[i] = (LevelBytes){.data = bytes[i], .size = i == wide ? wide_size : size};
    }
    Level_Directory(out, children, count);
}

static void put_tree(const char *root) {
    LevelBytes definitions = {0}, levels = {0}, six = {0}, seven = {0}, warps = {0}, leaf[2] = {0};
    uint8_t counters[32] = {7}, rows[60] = {0};
    const int32_t keys[3] = {3010, 3020, 6000};
    numbered(&definitions, 152, 64, 151, 120);
    numbered(&levels, 37, 8, 0, 8);
    const LevelBytes top[2] = {levels, {.data = counters, .size = sizeof counters}};
    Level_Directory(&six, top, 2);
    Level_Directory(&seven, top, 1);
    Level_Leaf(&leaf[0], keys, 4, 3, false);
    Level_Leaf(&leaf[1], rows, 20, 3, false);
    Level_Directory(&warps, leaf, 2);
    put(root, "data/world/scene_geometry.bin", definitions.data, definitions.size);
    put(root, "data/world/levels_index.bin", levels.data, levels.size);
    put(root, "data/world/section_06.bin", six.data, six.size);
    put(root, "data/world/section_07.bin", seven.data, seven.size);
    put(root, "data/world/warp_dests.bin", warps.data, warps.size);
    put(root, "levels/fixture/yard/spawns.json", k_spawns, strlen(k_spawns));
    LevelBytes *const made[] = {&definitions, &levels, &six, &seven, &warps, &leaf[0], &leaf[1]};
    for (size_t i = 0; i < sizeof made / sizeof made[0]; i++) Level_BytesFree(made[i]);
}

static uint32_t word(const uint8_t *at) {
    uint32_t value;
    memcpy(&value, at, sizeof value);
    return value;
}

static float real(const uint8_t *at) {
    float value;
    memcpy(&value, at, sizeof value);
    return value;
}

static const uint8_t *child(const uint8_t *at, uint32_t index) { return at + word(at + 4 + 4 * (size_t)index); }

static bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

/* Reads one root section and extends it. */
static uint8_t *extended(MoTechVfs *vfs, int group, const char *name) {
    char path[96], why[256] = "";
    void *bytes = nullptr;
    size_t size = 0;
    (void)snprintf(path, sizeof path, "data/world/%s.bin", name);
    CHECK(motech_vfs_read(vfs, path, &bytes, &size) == MOTECH_OK);
    CHECK(LevelRoot_Extend(vfs, group, &bytes, &size, why, sizeof why) == MOTECH_OK);
    return bytes;
}

static void test_definitions(MoTechVfs *vfs) {
    uint8_t *out = extended(vfs, 1, "scene_geometry");
    CHECK(word(out) == 156);
    /* MOVINGAI.c:45, MovingAI_ChooseTriggerDelay draws the wait between the floats at 32 and 36. */
    CHECK(real(child(out, 152) + 32) == 150 && real(child(out, 152) + 36) == 150);
    CHECK(real(child(out, 153) + 32) == 300 && real(child(out, 154) + 36) == 0);
    CHECK(child(out, 152)[0] == 149 && child(out, 153)[0] == 147 && child(out, 154)[0] == 141);
    const uint8_t *lift = child(out, 155);
    CHECK(lift[0] == 151);
    /* GAMEOBJECT_GETACTORHEIGHT.c:172 reads 0x1C to 0x28 for the reach. PLTFMCOL.c:60-82 reads the box at 0x14 on:
     * full width 0x20, height 0x24, full depth 0x28 and the centre at 0x2C, its top at centre plus height. */
    CHECK(near(real(lift + 0x1C), 100) && near(real(lift + 0x20), 100) && near(real(lift + 0x24), 25));
    CHECK(near(real(lift + 0x28), 200) && near(real(lift + 0x2C), 0) && near(real(lift + 0x30), -25));
    /* TRIGGERED_UPDATETRIGGEREDMOTION.c:325-328: rise 0x40, and radius 0x44 along angle 0x48. */
    CHECK(near(real(lift + 0x40), 200) && near(real(lift + 0x44), 150) && near(real(lift + 0x48), 1.5708f));
    /* PLAYERMATRIX.c, PlayerMatrix_AdvanceOpening divides the frame time by 0x4C, the trip in time units.
     * PlayerMatrix_UpdateOpeningDelay and UpdateClosingDelay wait for 0x60 and 0x64. */
    CHECK(near(real(lift + 0x4C), 75) && near(real(lift + 0x60), 30) && near(real(lift + 0x64), 60));
    /* PLAYERMATRIX.c: 0x100 waits for a rider, 0x800 until nobody rides, and 0x20000 stops the way back under a rider.
     * TRIGGERED_UPDATETRIGGEREDMOTION.c moves softly with 0 at 0x3D. */
    uint32_t moves;
    memcpy(&moves, lift + 0x38, sizeof moves);
    CHECK(moves == 0x4020900 && lift[0x3D] == 0);
    free(out);
}

static void test_level_tables(MoTechVfs *vfs) {
    uint8_t *index = extended(vfs, 5, "levels_index");
    /* The directory ends with the one pack arena, level 64. */
    CHECK(word(index) == 65 && child(index, 36)[0] == 36 && word(index + 4 + (size_t)4 * 64) == word(index + 4 + (size_t)4 * 65));
    free(index);
    uint8_t *six = extended(vfs, 6, "section_06");
    const uint8_t *levels = child(six, 0);
    CHECK(word(six) == 2 && word(levels) == 65 && child(six, 1)[0] == 7 && child(levels, 36)[0] == 36);
    const uint8_t *yard = child(levels, 64);
    CHECK(word(yard) == 3);
    /* The start has no state bit, the 3 items and the lift have one. */
    CHECK(word(child(child(yard, 0), 0)) == 5 && child(child(yard, 0), 1)[0] == 0x1E);
    CHECK(word(child(child(yard, 1), 0)) == 0 && word(child(child(yard, 2), 0)) == 0);
    free(six);
    uint8_t *seven = extended(vfs, 7, "section_07");
    const uint8_t *regions = child(child(child(seven, 0), 64), 0);
    CHECK(word(child(regions, 0)) == LEVEL_ROOT_REGIONS);
    CHECK(word(regions + 12) - word(regions + 8) == 2736);
    free(seven);
}

static void test_warps(MoTechVfs *vfs) {
    uint8_t *out = extended(vfs, 8, "warp_dests");
    const uint8_t *keys = child(out, 0), *rows = child(out, 1);
    CHECK(word(keys + 4) == 9 && word(rows) == 20 && word(rows + 4) == 9);
    CHECK(word(keys + 8 + 4) == 3020 && word(keys + 8 + 8) == 3650 && word(keys + 8 + 32) == 6000);
    const uint8_t *start = rows + 8 + (size_t)2 * 20;
    CHECK(real(start) == 50 && real(start + 8) == 100 && real(start + 12) == 0.5f);
    CHECK(word(start + 16) == (64u | 0xFFFF0000u));
    free(out);
}

/* An arena that does not read is hidden once and adds no row, and the one before it keeps all of its own. */
static void test_broken(MoTechVfs *vfs) {
    s_broken = true;
    uint8_t *definitions = extended(vfs, 1, "scene_geometry");
    CHECK(s_hides == 1 && word(definitions) == 156 && strstr(s_reason, "levels/fixture/pit/spawns.json"));
    free(definitions);
    uint8_t *six = extended(vfs, 6, "section_06");
    const uint8_t *levels = child(six, 0);
    CHECK(word(levels) == 66 && word(child(levels, 64)) == 3 && word(child(levels, 65)) == 3);
    free(six);
    uint8_t *warps = extended(vfs, 8, "warp_dests");
    CHECK(word(child(warps, 0) + 4) == 9);
    free(warps);
    uint32_t first = 0;
    char why[256] = "";
    CHECK(LevelRoot_FirstDefinition(vfs, 66, &first, why, sizeof why) == MOTECH_OK && first == 156);
    CHECK(s_hides == 1);
    s_broken = false;
}

/* The size of a directory is its last offset. */
static size_t directory_size(const uint8_t *at) { return word(at + 4 + 4 * (size_t)word(at)); }

/* The state the game wrote into a bit set section comes over into the longer one that a second arena needs. */
static void test_carried(MoTechVfs *vfs) {
    uint8_t *old = extended(vfs, 6, "section_06");
    const size_t old_size = directory_size(old);
    uint8_t *base_level = (uint8_t *)child(child(old, 0), 36);
    uint8_t *flags = (uint8_t *)child(old, 1);
    uint8_t *arena_bits = (uint8_t *)child(child(child(old, 0), 64), 0);
    base_level[0] = 0xAB;
    flags[0] = 0x55;
    arena_bits[8] = 0x5A;
    s_broken = true; /* two arenas */
    uint8_t *fresh = extended(vfs, 6, "section_06");
    LevelRoot_CarryBits(6, old, old_size, fresh, directory_size(fresh));
    CHECK(word(child(fresh, 0)) == 66);
    CHECK(child(child(fresh, 0), 36)[0] == 0xAB && child(fresh, 1)[0] == 0x55);
    CHECK(child(child(child(fresh, 0), 64), 0)[8] == 0x5A);
    s_broken = false;
    free(old);
    free(fresh);
}

/* The yard with these members in place of the end of its spawns.json. */
static void with_members(char *out, size_t size, const char *members) {
    CHECK(snprintf(out, size, "%.*s,%s}", (int)strlen(k_spawns) - 1, k_spawns, members) > 0);
}

/* A flag comes with 1 to 4 bases and every row is a place and nothing else. */
static void test_capture(MoTechVfs *vfs, const char *root) {
    static const char *const bad[] = {
        "\"flag\":{\"position\":[0,0,5]}",
        "\"bases\":[{\"position\":[0,0,5]}]",
        "\"flag\":{\"position\":[0,0,5]},\"bases\":[]",
        "\"flag\":{\"position\":[0,0,5]},\"bases\":{\"position\":[0,0,5]}",
        "\"flag\":{\"position\":[0,0]},\"bases\":[{\"position\":[0,0,5]}]",
        "\"flag\":{\"position\":[0,0,5],\"yaw\":0},\"bases\":[{\"position\":[0,0,5]}]",
        "\"flag\":{\"position\":[0,0,5]},\"bases\":[{\"position\":[0,0,5],\"team\":1}]",
        ("\"flag\":{\"position\":[0,0,5]},\"bases\":[{\"position\":[0,0,1]},{\"position\":[0,0,2]},"
        "{\"position\":[0,0,3]},{\"position\":[0,0,4]},{\"position\":[0,0,5]}]")};
    char why[256] = "", text[sizeof k_spawns + 256];
    LevelSpawns spawns;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        with_members(text, sizeof text, bad[i]);
        put(root, "bad/spawns.json", text, strlen(text));
        CHECK(LevelRoot_Spawns(vfs, "bad", &spawns, why, sizeof why) != MOTECH_OK);
    }
    with_members(text, sizeof text, "\"flag\":{\"position\":[1,2,3]},\"bases\":[{\"position\":[4,5,6]},{\"position\":[7,8,9]}]");
    put(root, "levels/fixture/yard/spawns.json", text, strlen(text));
    CHECK(LevelRoot_Spawns(vfs, s_yard.directory, &spawns, why, sizeof why) == MOTECH_OK);
    CHECK(spawns.base_count == 2 && spawns.flag[2] == 3 && spawns.bases[1][0] == 7);
    CHECK(LevelRoot_ActorCount(&spawns, 1) == 8);
}

/* Reads the arenas through a vfs that no read used before, with these modes. Gives the actor bits of the yard. */
static uint32_t actors_with(MoTechVfs *vfs, const char *root, uint32_t modes) {
    CHECK(motech_vfs_add_layer(vfs, "base", root) == MOTECH_OK);
    s_yard.modes = modes;
    s_hides = 0;
    uint8_t *definitions = extended(vfs, 1, "scene_geometry");
    uint8_t *six = extended(vfs, 6, "section_06");
    /* The flag and the bases use definitions of the cartridge and add none. */
    CHECK(word(definitions) == (s_hides ? 152u : 156u));
    const uint32_t actors = word(child(child(child(child(six, 0), 64), 0), 0));
    free(definitions);
    free(six);
    return actors;
}

/* An arena lists the mode flag exactly when it places one. Runs after test_capture gave the yard a flag. */
static void test_flag_mode(const char *root) {
    const uint32_t frag = 1u << PACK_MODE_FRAG, flag = 1u << PACK_MODE_FLAG;
    MoTechVfs *fresh[4];
    for (int i = 0; i < 4; i++) fresh[i] = motech_vfs_create();
    CHECK(actors_with(fresh[0], root, frag | flag) == 8 && s_hides == 0);
    CHECK(actors_with(fresh[1], root, frag) == 1 && s_hides == 1 && strstr(s_reason, "does not list the mode flag"));
    put(root, "levels/fixture/yard/spawns.json", k_spawns, strlen(k_spawns));
    CHECK(actors_with(fresh[2], root, frag | flag) == 1 && s_hides == 1 && strstr(s_reason, "places no flag"));
    CHECK(actors_with(fresh[3], root, frag) == 5 && s_hides == 0);
    for (int i = 0; i < 4; i++) motech_vfs_destroy(fresh[i]);
}

static void test_refusals(MoTechVfs *vfs, const char *root) {
    char why[256] = "", text[sizeof k_spawns];
    LevelSpawns spawns;
    CHECK(LevelRoot_Spawns(vfs, s_yard.directory, &spawns, why, sizeof why) == MOTECH_OK);
    CHECK(spawns.start_count == 6 && spawns.item_count == 3 && spawns.kill_count == 1);
    memcpy(text, k_spawns, sizeof text);
    memcpy(strstr(text, "\"ammo\"") + 1, (const char[4]){'r', 'o', 'c', 'k'}, 4);
    put(root, "bad/spawns.json", text, strlen(text));
    CHECK(LevelRoot_Spawns(vfs, "bad", &spawns, why, sizeof why) != MOTECH_OK);
    CHECK(strstr(why, "bad/spawns.json") != nullptr);
    CHECK(LevelRoot_Spawns(vfs, "absent", &spawns, why, sizeof why) != MOTECH_OK);
}

int main(void) {
    char root[] = "/tmp/level_root.XXXXXX";
    CHECK(mkdtemp(root) != nullptr);
    put_tree(root);
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(motech_vfs_add_layer(vfs, "base", root) == MOTECH_OK);

    void *bytes = root;
    size_t size = 4;
    char why[64];
    CHECK(LevelRoot_Extend(vfs, 8, &bytes, &size, why, sizeof why) == MOTECH_OK);
    CHECK(bytes == root && size == 4);

    s_installed = true;
    test_definitions(vfs);
    test_level_tables(vfs);
    test_warps(vfs);
    test_broken(vfs);
    test_carried(vfs);
    test_refusals(vfs, root);
    test_capture(vfs, root);
    test_flag_mode(root);
    motech_vfs_destroy(vfs);
    return failures != 0;
}
