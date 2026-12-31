/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The arena zones: water over wet floors, dry space around it and never under a flat dry tile, the fog of the records
 * and each refusal. */
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700 /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include "../../assets/tests/pack_fixture.h"
#include "level/level_zone.h"
#include "motech/status.h"

/* Metres. A floor at 0, a pool bed of 4 by 4 at -3 with a bank of 71 degrees on its x = 8 side, and a shelf at -2 that
 * hangs over the bed and crosses its sides. */
static float s_verts[][3] = {{0, 0, 0},  {20, 0, 0},  {20, 0, 20}, {0, 0, 20},  {4, -3, 4}, {8, -3, 4},
                             {8, -3, 8}, {4, -3, 8},  {9, 0, 4},   {9, 0, 8},   {3, -2, 5}, {6, -2, 5}, {6, -2, 7}};
static uint32_t s_tris[][3] = {{0, 2, 1}, {0, 3, 2}, {4, 6, 5}, {4, 7, 6}, {5, 6, 9}, {5, 9, 8}, {10, 12, 11}};
static uint16_t s_surface[] = {0, 0, 1, 1, 1, 1, 1};
static Pack_Surface s_surfaces[] = {{.solid = true},
                                    {.solid = true, .wet = true, .water_y = -0.5f},
                                    {.solid = true, .wet = true, .water_y = -1.0f}};

/* One row of a leaf that is stored in byte planes. */
static void row_of(const LevelBytes *section, int leaf, uint32_t index, uint8_t *row, uint32_t *count) {
    uint32_t offset, size;
    memcpy(&offset, section->data + 4 + 4 * (size_t)leaf, 4);
    memcpy(&size, section->data + offset, 4);
    memcpy(count, section->data + offset + 4, 4);
    for (uint32_t b = 0; row && b < size; ++b) row[b] = section->data[offset + 8 + b * *count + index];
}

static int32_t word_at(const uint8_t *at) {
    int32_t value;
    memcpy(&value, at, 4);
    return value;
}

typedef struct Held {
    int water, ranged, flat;
} Held;

/* The zones that hold a point, by the test the game applies, in units. The point is given by its x in the pack, and the
 * game holds it at -x. */
static Held zones_at(const LevelBytes *section, float pack_x, float y, float z) {
    const float x = -pack_x;
    Held held = {0};
    uint32_t triangles;
    row_of(section, 2, 0, nullptr, &triangles);
    for (uint32_t i = 0; i < triangles; ++i) {
        uint8_t tri[20] = {0}, vertex[16] = {0};
        uint32_t count;
        uint16_t flags;
        float v[3][3], ceiling = 0;
        row_of(section, 2, i, tri, &count);
        memcpy(&flags, tri + 2, 2);
        for (int c = 0; c < 3; ++c) {
            uint16_t at;
            memcpy(&at, tri + 4 + 2 * (size_t)c, 2);
            row_of(section, 1, at, vertex, &count);
            for (int k = 0; k < 3; ++k) v[c][k] = (float)word_at(vertex + 4 * (size_t)k) * 0.029296875f;
            ceiling = (float)word_at(vertex + 12) * 0.029296875f;
        }
        bool inside = true;
        for (int c = 0; c < 3; ++c) {
            const float *a = v[c], *b = v[(c + 1) % 3];
            inside = inside && (b[2] - a[2]) * (x - a[0]) + (a[0] - b[0]) * (z - a[2]) >= 0.0f;
        }
        if (!inside) continue;
        if (!((unsigned)flags & 0x40U)) ++held.flat;
        else if (v[0][1] <= y && y <= ceiling) {
            if ((unsigned)flags & 1U) ++held.water;
            else ++held.ranged;
        }
    }
    return held;
}

int main(void) {
    char root[64];
    fx_tree(root, sizeof root);
    /* The first region record of level 0: one row of 100 bytes in byte planes, under a directory of four. */
    uint8_t level0[24 + 8 + 100] = {0};
    const uint32_t head[8] = {4, 24, 132, 132, 132, 132, 100, 1};
    memcpy(level0, head, sizeof head);
    level0[32 + 3] = 0x5A; /* the alpha of the fog colour, which a pack record keeps */
    fx_write(root, "base", "levels/0000/collision.bin", level0, sizeof level0);
    MoTechVfs *vfs = fx_mount(root, nullptr);

    static const Pack_Arena arena = {.level = 64, .name = "fixture:yard"};
    static R_Rig rig = {.fog_color = {1, 0, 0}, .fog_near = 500, .fog_far = 5000, .underwater = true,
                        .underwater_color = {0, 0, 1}, .underwater_near = 0, .underwater_far = 1000};
    Pack_ArenaFile file = {.surfaces = s_surfaces,
                           .surface_count = 3,
                           .solid = {.verts = s_verts, .vert_count = 13, .tris = s_tris, .surface = s_surface,
                                     .tri_count = 6}};
    const LevelSource source = {.vfs = vfs, .arena = &arena, .file = &file, .rig = &rig, .low = {0, 0, 0},
                                .high = {20, 3, 20}};
    char why[256] = "";
    LevelBytes out = {0};
    CHECK(LevelZone_Build(&source, &out, why, sizeof why) == MOTECH_OK);
    if (!out.data) return 1;

    uint8_t record[100] = {0};
    uint32_t records;
    row_of(&out, 0, 1, record, &records);
    float far_at, height;
    memcpy(&far_at, record + 0x10, 4);
    memcpy(&height, record + 0x20, 4);
    /* 1000 * 5000 * (500 - 16) / (500 * (5000 - 16)) */
    CHECK(records == 2 && record[0] == 255 && record[3] == 0x5A && record[6] == 255);
    CHECK(word_at(record + 0x08) == 971 && word_at(record + 0x0C) == 0 && far_at == 5000.0f && height == -25.0f);

    /* Over the dry floor, then in, over and beside the pool. Heights and places are units. */
    Held held = zones_at(&out, 701, 1, 703);
    CHECK(held.flat >= 1 && held.water == 0 && held.ranged == 0);
    held = zones_at(&out, 311, -100, 287);
    CHECK(held.flat == 0 && held.water == 1 && held.ranged == 0);
    held = zones_at(&out, 311, -150, 287);
    CHECK(held.water == 1); /* resting on the bed */
    held = zones_at(&out, 311, 40, 287);
    CHECK(held.flat == 0 && held.water == 0 && held.ranged == 1);
    held = zones_at(&out, 193, 1, 287);
    CHECK(held.flat == 1 && held.water == 0 && held.ranged == 0);
    /* The water stands over the steep bank too, down to its face, and ends where the bank leaves it. */
    held = zones_at(&out, 411, -60, 287);
    CHECK(held.flat == 0 && held.water == 1);
    held = zones_at(&out, 411, 40, 287);
    CHECK(held.flat == 0 && held.water == 0 && held.ranged == 1);
    held = zones_at(&out, 445, 1, 287);
    CHECK(held.flat == 1 && held.water == 0 && held.ranged == 0);
    held = zones_at(&out, -311, -100, 287); /* nothing lies at the pool's place unmirrored */
    CHECK(held.water == 0);
    Level_BytesFree(&out);

    /* A shelf in the same water: water over it and under it, no dry tile through it, and dry ground at its sides. */
    file.solid.tri_count = 7;
    CHECK(LevelZone_Build(&source, &out, why, sizeof why) == MOTECH_OK);
    if (!out.data) return 1;
    held = zones_at(&out, 281, -50, 287);
    CHECK(held.flat == 0 && held.water == 2);
    held = zones_at(&out, 281, -140, 287);
    CHECK(held.flat == 0 && held.water == 1);
    held = zones_at(&out, 191, -50, 257);
    CHECK(held.flat == 0 && held.water == 1);
    held = zones_at(&out, 151, 1, 287);
    CHECK(held.flat == 1 && held.water == 0 && held.ranged == 0);
    Level_BytesFree(&out);
    file.solid.tri_count = 6;

    rig.underwater = false;
    CHECK(LevelZone_Build(&source, &out, why, sizeof why) != MOTECH_OK && strstr(why, "fixture:yard") &&
          strstr(why, "underwater"));
    Level_BytesFree(&out);
    rig.underwater = true;
    file.solid.tri_count = 7;
    s_surface[6] = 2; /* the shelf names a water of another height */
    CHECK(LevelZone_Build(&source, &out, why, sizeof why) != MOTECH_OK && strstr(why, "one over the other"));
    Level_BytesFree(&out);

    motech_vfs_destroy(vfs);
    fx_drop(root);
    return failures != 0;
}
