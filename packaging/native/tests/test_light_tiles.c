/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The walls and the light tiles of a made room, read as the import reads those of a level. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "light_tiles_room.h"
#include "packaging/native/inst_light_tiles.h"
#include "packaging/native/inst_light_walls.h"

enum { FACES = 12 };

/** The six sides of the room, each as four corners that turn counter clockwise seen from inside. */
static const double k_sides[6][4][3] = {
    {{0, 0, 0}, {0, 0, 8}, {8, 0, 8}, {8, 0, 0}}, {{0, 4, 0}, {0, 4, 8}, {8, 4, 8}, {8, 4, 0}},
    {{0, 0, 0}, {8, 0, 0}, {8, 4, 0}, {0, 4, 0}}, {{8, 0, 8}, {0, 0, 8}, {0, 4, 8}, {8, 4, 8}},
    {{0, 0, 8}, {0, 0, 0}, {0, 4, 0}, {0, 4, 8}}, {{8, 0, 0}, {8, 0, 8}, {8, 4, 8}, {8, 4, 0}}};

static InstLightFace s_faces[FACES];
static InstLightWalls s_walls;
static float s_old[4096][3];

static void make_room(void) {
    static const size_t corners[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 2, 1}, {0, 3, 2}}};
    for (size_t i = 0; i < FACES; ++i) {
        s_faces[i].piece = (uint32_t)(i / 2);
        for (size_t c = 0; c < 3; ++c) /* the ceiling is a sheet like the floor, seen from its other side */
            memcpy(s_faces[i].corner[c], k_sides[i / 2][corners[i / 2 == 1][i % 2][c]], sizeof s_faces[i].corner[c]);
    }
}

static const float (*look(void *context, size_t wall))[3] {
    size_t *asked = context;
    Test_Check(wall == (*asked)++, "the walls are asked for in turn");
    for (size_t i = 0; i < sizeof s_old / sizeof *s_old; ++i)
        memcpy(s_old[i], k_old[wall != 0], sizeof s_old[i]);
    return (const float (*)[3])s_old;
}

static void test_walls(void) {
    Test_Check(inst_light_walls_make(s_faces, FACES, 2.0, &s_walls) && s_walls.count == 6,
               "two triangles of one plane are one wall");
    for (size_t i = 0; i < s_walls.count; ++i) {
        const InstLightWall *wall = &s_walls.walls[i];
        const int small = wall->size[0] < wall->size[1] ? 0 : 1;
        Test_Check(wall->count == 2 && wall->size[!small] == 18 && wall->size[small] == (i < 2 ? 18 : 10),
                   "a wall has two texels a metre and a border");
        double weights[3];
        const uint32_t face = inst_light_walls_face(&s_walls, s_faces, i, 0, 0, weights);
        Test_Check(face / 2 == i && weights[0] + weights[1] + weights[2] > 0.999999, "a corner texel lies on its wall");
    }
    InstLightWalls other;
    Test_Check(inst_light_walls_make(s_faces, FACES, 3.0, &other) &&
                   inst_light_walls_check(&other) != inst_light_walls_check(&s_walls),
               "walls of other sizes have another check");
    inst_light_walls_free(&other);
    Test_Check(!inst_light_walls_make(s_faces, FACES, 1e6, &other) && !other.walls, "a wall that fits no image is refused");
}

static bool unpack(const uint8_t *bytes, size_t size, int wider, uint8_t *light, uint8_t *open) {
    InstLightTiles tiles;
    InstLightTile walls[6];
    size_t asked = 0;
    if (!inst_light_tiles_open(bytes, size, &tiles))
        return false;
    for (size_t i = 0; i < 6; ++i) {
        const InstLightWall *wall = &s_walls.walls[i];
        walls[i] = (InstLightTile){wall->size[0] - (i == 0 ? wider : 0), wall->size[1], wall->corner[0], wall->corner[1]};
    }
    return inst_light_tiles_unpack(&tiles, walls, 6, look, &asked, INST_LIGHT_WIDTH, light, open);
}

static void test_room(void) {
    InstLightTiles tiles;
    const size_t texels = INST_LIGHT_WIDTH * s_walls.height;
    uint8_t *light = calloc(texels, 3), *open = calloc(texels, 4);
    Test_Check(light && open, "memory");
    Test_Check(inst_light_tiles_open(k_room, sizeof k_room, &tiles) && tiles.density == 2.0f && tiles.named_count == 1 &&
                   strcmp(tiles.named[0].name, "key") == 0 && tiles.named[0].channel == 0,
               "the head names the lamp of the room");
    Test_Check(tiles.walls == inst_light_walls_check(&s_walls), "the room has the walls that the baker saw");
    Test_Check(unpack(k_room, sizeof k_room, 0, light, open), "the numbers end where the walls do");
    for (size_t i = 0; i < sizeof k_texels / sizeof *k_texels; ++i) {
        const int *texel = k_texels[i];
        const InstLightWall *wall = &s_walls.walls[texel[0]];
        const size_t at = (size_t)(wall->corner[1] + texel[2]) * INST_LIGHT_WIDTH + (size_t)(wall->corner[0] + texel[1]);
        for (size_t k = 0; k < 3; ++k)
            Test_Check(abs(light[3 * at + k] - texel[3 + k]) <= 4, "a texel has the light that the baker gave it");
        Test_Check(open[4 * at] == texel[6], "the visibility comes back without a loss");
    }
    Test_Check(!unpack(k_room, sizeof k_room, 1, light, open), "without the true walls the numbers do not part");
    free(light);
    free(open);
}

static void test_broken(void) {
    static uint8_t copy[sizeof k_room];
    const size_t texels = INST_LIGHT_WIDTH * s_walls.height;
    uint8_t *light = calloc(texels, 3), *open = calloc(texels, 4);
    Test_Check(light && open, "memory");
    for (size_t size = 0; size < sizeof k_room; ++size)
        Test_Check(!unpack(k_room, size, 0, light, open), "a file that ends early is refused");
    static const size_t places[] = {0, 4, 240}; /* the name, the version and the count of the lamps */
    for (size_t i = 0; i < sizeof places / sizeof *places; ++i) {
        memcpy(copy, k_room, sizeof copy);
        copy[places[i]] = 0xFF;
        Test_Check(!unpack(copy, sizeof copy, 0, light, open), "a broken head is refused");
    }
    for (size_t i = 250; i < sizeof copy; ++i) { /* broken numbers may pass, and must not leave their walls */
        memcpy(copy, k_room, sizeof copy);
        copy[i] ^= 0x5A;
        (void)unpack(copy, sizeof copy, 0, light, open);
    }
    free(light);
    free(open);
}

int main(void) {
    make_room();
    test_walls();
    test_room();
    test_broken();
    inst_light_walls_free(&s_walls);
    return 0;
}
