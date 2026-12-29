/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The placed actors of a pack arena, its kill boxes, its pads and its lifts. The arena list and the arena reader are faked
 * seams, the virtual file system is the real one over a generated tree. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "assets/pack_additive.h"
#include "assets/pack_arena.h"
#include "level/level_things.h"
#include "motech/status.h"

static int failures;
#define CHECK(x) do { if (!(x)) { (void)fprintf(stderr, "level_things:%d: %s\n", __LINE__, #x); failures++; } } while (0)

static const Pack_Arena s_yard = {.level = 64, .pack = "fixture", .id = "yard", .name = "fixture:yard",
                                  .directory = "levels/fixture/yard"};

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) { return level == 64 ? &s_yard : nullptr; }

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    (void)pack; (void)list; (void)id; (void)why;
}

int Pack_ArenaLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity) {
    (void)vfs; (void)directory; (void)out; (void)why; (void)capacity;
    return MOTECH_ERR_NOT_FOUND;
}

void Pack_ArenaFree(Pack_ArenaFile *file) { (void)file; }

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
    "{\"position\":[1,0,2],\"yaw\":1.5707964},{\"position\":[2,0,2],\"yaw\":0},{\"position\":[3,0,2],\"yaw\":0},"
    "{\"position\":[4,0,2],\"yaw\":0},{\"position\":[5,0,2],\"yaw\":0},{\"position\":[6,0,2],\"yaw\":0}],"
    "\"items\":[{\"kind\":\"health\",\"position\":[0,0,1],\"seconds\":10}],"
    "\"flag\":{\"position\":[7,1,8]},\"bases\":[{\"position\":[-7,0,8]},{\"position\":[7,0,-8]}],"
    "\"kill\":[{\"low\":[4,-4,4],\"high\":[6,0,6]}]}";

/* Row number of a leaf in byte planes. */
static void row_of(const LevelBytes *leaf, uint32_t count, uint32_t number, uint8_t out[40]) {
    for (uint32_t j = 0; j < 40; j++) out[j] = leaf->data[8 + j * count + number];
}

static uint16_t half(const uint8_t *at) {
    uint16_t value;
    memcpy(&value, at, sizeof value);
    return value;
}

static float real(const uint8_t *at) {
    float value;
    memcpy(&value, at, sizeof value);
    return value;
}

static void test_actors(MoTechVfs *vfs) {
    static Pack_Lift lift = {.stops = {{2, 1, 3}, {2, 4, 3}}};
    static Pack_Teleporter teleporter = {{1, 0, 1}, {2, 1, 2}, {8, 0, 8}, 1.5f};
    static Pack_Spring spring = {{3, 0, 1}, {4, 1, 2}, {3, 6, 9}, 0.5f};
    const Pack_ArenaFile file = {.lifts = &lift, .lift_count = 1, .teleporters = &teleporter, .teleporter_count = 1,
                                 .springs = &spring, .spring_count = 1};
    const LevelSource source = {.vfs = vfs, .arena = &s_yard, .file = &file};
    LevelBytes actors = {0};
    char why[256] = "";
    uint8_t row[40];
    uint32_t count = 0;
    CHECK(LevelThings_Build(&source, &actors, why, sizeof why) == MOTECH_OK);
    memcpy(&count, actors.data + 4, sizeof count);
    CHECK(count == 6 && actors.size >= 8 + 6 * 40);
    /* The fields of LevelPlacedActorRecord: object 28, type 30, region 32, definition 34, angle 36, flags 38. */
    row_of(&actors, count, 0, row);
    CHECK(half(row + 28) == 174 && half(row + 30) == 1120 && half(row + 32) == 0xFFFF && half(row + 34) == 79);
    CHECK(half(row + 36) == 16384 && row[38] == 4 && row[39] == 255);
    CHECK(real(row + 4) == 50 && real(row + 12) == 100 && real(row + 16) == 0.5f);
    row_of(&actors, count, 1, row);
    CHECK(half(row + 28) == 274 && half(row + 30) == 1604 && half(row + 34) == 152 && row[38] == 1);
    row_of(&actors, count, 2, row);
    CHECK(half(row + 28) == 297 && half(row + 30) == 1602 && half(row + 34) == 153);
    CHECK(real(row + 4) == 100 && real(row + 8) == 50 && real(row + 12) == 150);
    /* The rows of the cartridge levels 16, 23 and 33: each base, then the flag. */
    for (uint32_t i = 0; i < 2; i++) {
        row_of(&actors, count, 3 + i, row);
        CHECK(half(row + 28) == 148 + i && half(row + 30) == 1619 + i && half(row + 34) == 76 && row[38] == 5);
        CHECK(real(row + 4) == (i ? 350 : -350) && real(row + 12) == (i ? -400 : 400));
    }
    row_of(&actors, count, 5, row);
    CHECK(half(row + 28) == 184 && half(row + 30) == 1603 && half(row + 34) == 122 && row[38] == 1);
    CHECK(real(row + 4) == 350 && real(row + 8) == 50 && real(row + 12) == 400);
    Level_BytesFree(&actors);
}

static void test_kills(void) {
    const float inside[3] = {250, -100, 250}, above[3] = {250, 1, 250}, beside[3] = {199, -100, 250};
    CHECK(LevelThings_InBoxes(64, inside));
    CHECK(!LevelThings_InBoxes(64, above) && !LevelThings_InBoxes(64, beside));
    CHECK(!LevelThings_InBoxes(65, inside) && !LevelThings_InBoxes(3, inside));
    CHECK(!LevelThings_Kills(inside)); /* no pack arena is in play, as on a cartridge level */
}

static void test_pads(void) {
    const float on_teleporter[3] = {75, 0, 100}, on_spring[3] = {160, 50, 60}, over[3] = {75, 51, 75};
    const Pack_Teleporter *teleporter = LevelThings_TeleporterAt(64, on_teleporter);
    const Pack_Spring *spring = LevelThings_SpringAt(64, on_spring);
    CHECK(teleporter && teleporter->destination[0] == 8 && teleporter->yaw == 1.5f);
    CHECK(spring && spring->landing[1] == 6);
    CHECK(!LevelThings_SpringAt(64, on_teleporter) && !LevelThings_TeleporterAt(64, on_spring));
    CHECK(!LevelThings_TeleporterAt(64, over) && !LevelThings_TeleporterAt(65, on_teleporter));
    CHECK(!LevelThings_TeleporterAt(3, on_teleporter) && !LevelThings_SpringAt(0, on_spring));
    CHECK(LevelThings_InPlay() == 0);
    const Pack_ArenaFile many = {.spring_count = LEVEL_ROOT_PADS + 1}, none = {0};
    CHECK(LevelThings_RegisterPads(64, &many) == MOTECH_ERR_INVALID);
    CHECK(LevelThings_RegisterPads(3, &none) == MOTECH_ERR_INVALID);
}

/* An arc without drag tops out at the rise over its higher end and comes down on the landing, up as well as down. */
static void test_throw(void) {
    static const Pack_Spring springs[] = {{{0}, {1, 1, 1}, {3, 6, 9}, 0.5f}, {{0}, {1, 1, 1}, {-20, -8, 4}, 2}};
    const float feet[3] = {25, 10, 30}, gravity = 2100;
    for (size_t i = 0; i < sizeof springs / sizeof *springs; i++) {
        const Pack_Spring *spring = &springs[i];
        const float high = fmaxf(feet[1], spring->landing[1] * 50) + spring->rise * 50;
        float speed[3];
        LevelThings_Throw(spring, feet, gravity, speed);
        CHECK(speed[1] > 0 && fabsf(feet[1] + speed[1] * speed[1] / (2 * gravity) - high) < 0.1f);
        const float seconds = speed[1] / gravity + sqrtf(2 * (high - spring->landing[1] * 50) / gravity);
        CHECK(fabsf(feet[0] + speed[0] * seconds - spring->landing[0] * 50) < 0.1f);
        CHECK(fabsf(feet[1] + speed[1] * seconds - gravity * seconds * seconds / 2 - spring->landing[1] * 50) < 0.1f);
        CHECK(fabsf(feet[2] + speed[2] * seconds - spring->landing[2] * 50) < 0.1f);
    }
}

/* A flight that a wall held for a while, or a ceiling over the pad, still comes down on the landing. It never goes at more than twice its
 * pace, and one that fell under the landing stops. */
static void test_steer(void) {
    static const Pack_Spring spring = {{-1, 0, -1}, {1, 1, 1}, {10, 4, 0}, 1};
    const float gravity = 2100, tick = 1.0f / 60.0f;
    for (int kind = 0; kind < 6; kind++) {
        const int held = kind % 3 * 10;
        const float ceiling = kind < 3 ? 1000.0f : 60.0f; /* over the first two metres of the way */
        float feet[3] = {0, 0, 0}, speed[3];
        LevelThings_Throw(&spring, feet, gravity, speed);
        const float pace = speed[0];
        for (int i = 0; speed[1] > 0 || feet[1] > 200 || feet[0] < 100; i++) {
            LevelThings_Steer(&spring, feet, gravity, i < 180, speed);
            CHECK(i < 400);
            if (i >= 400) return;
            CHECK(speed[0] <= pace * 2.05f && speed[2] == 0);
            if (i >= held) feet[0] += speed[0] * tick;
            feet[1] += (speed[1] - gravity * tick / 2) * tick;
            speed[1] -= gravity * tick;
            if (feet[0] < 100 && feet[1] > ceiling) {
                feet[1] = ceiling;
                speed[1] = 0;
            }
        }
        CHECK(fabsf(feet[0] - 500) < 20);
    }
    const float under[3] = {400, 100, 0};
    float speed[3] = {9, -10, 9};
    LevelThings_Steer(&spring, under, gravity, false, speed);
    CHECK(speed[0] == 0 && speed[1] == -10 && speed[2] == 0);
    CHECK(!LevelThings_Spring(64, 1) && !LevelThings_Spring(3, 0));
    const Pack_Spring *kept = LevelThings_Spring(64, 0);
    CHECK(kept && kept->landing[1] == 6 && LevelThings_SpringNumber(64, kept) == 0);
}

static void test_lifts(void) {
    const float moved[3] = {0, 120, 0};
    float offset[3] = {9, 9, 9};
    uint32_t lift = 0;
    CHECK(!LevelThings_LiftRuns(0, false) && LevelThings_LiftRuns(0, true));
    CHECK(!LevelThings_LiftRuns(0, true) && LevelThings_LiftRuns(0, false));
    LevelThings_LiftSet(0, moved);
    LevelThings_LiftGet(0, offset);
    CHECK(offset[1] == 120 && offset[0] == 0);
    LevelThings_Register(64, 1, 1, nullptr, 0); /* a new match finds every lift at rest */
    LevelThings_LiftGet(0, offset);
    CHECK(offset[1] == 0);
    CHECK(!LevelThings_LiftOf(2, &lift));
}

int main(void) {
    char root[] = "/tmp/level_things.XXXXXX";
    const uint32_t definitions = 152;
    float low[3], high[3];
    char why[256] = "";
    CHECK(mkdtemp(root) != nullptr);
    put(root, "data/world/scene_geometry.bin", &definitions, sizeof definitions);
    put(root, "levels/fixture/yard/spawns.json", k_spawns, strlen(k_spawns));
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(motech_vfs_add_layer(vfs, "base", root) == MOTECH_OK);
    CHECK(LevelThings_Bounds(vfs, s_yard.directory, low, high, why, sizeof why) == MOTECH_OK);
    CHECK(low[1] == -3 && high[0] == 10);
    test_actors(vfs);
    test_kills();
    test_pads();
    test_throw();
    test_steer();
    test_lifts();
    motech_vfs_destroy(vfs);
    return failures != 0;
}
