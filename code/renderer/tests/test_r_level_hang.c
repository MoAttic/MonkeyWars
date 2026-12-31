/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platforms of a level that hang over a floor, found among its walls. The defects this guards against are a floating platform
 * that casts nothing onto the floor, as in Basic Training, and a ceiling that darkens the whole room below it. */
#include "renderer/r_level_hang.h"

#include "test_check.h"

#include <math.h>
#include <string.h>

/** The pieces of the made level. A platform of two slabs, a walkway along a wall, a step on the floor and a closed room. */
enum { FLOOR = 1, SLAB, SLAB_BESIDE, WALKWAY, STEP, WALL, ROOM, ROOF, PIECES = ROOF };
enum { MOST = 12 };

static float s_walls[MOST][3][3];
static size_t s_count;

/** Adds a flat square that looks up or down. */
static void flat_add(float x, float z, float wide, float deep, float y, bool up) {
    const float a[3] = {x, y, z}, b[3] = {x + wide, y, z}, c[3] = {x + wide, y, z + deep}, d[3] = {x, y, z + deep};
    const float *const corners[2][3] = {{a, up ? c : b, up ? b : c}, {a, up ? d : c, up ? c : d}};
    for (int i = 0; i < 2; ++i, ++s_count)
        for (int k = 0; k < 3; ++k)
            memcpy(s_walls[s_count][k], corners[i][k], sizeof s_walls[s_count][k]);
}

/** Adds an upright wall between two places. */
static void upright_add(float x, float z, float to_x, float to_z, float low, float high) {
    const float a[3] = {x, low, z}, b[3] = {to_x, low, to_z}, c[3] = {to_x, high, to_z}, d[3] = {x, high, z};
    const float *const corners[2][3] = {{a, b, c}, {a, c, d}};
    for (int i = 0; i < 2; ++i, ++s_count)
        for (int k = 0; k < 3; ++k)
            memcpy(s_walls[s_count][k], corners[i][k], sizeof s_walls[s_count][k]);
}

/** Hands the gathered walls over as one piece. */
static void piece_give(uint32_t piece) {
    static const R_WallSkin skins[MOST] = {0};
    Test_Check(R_LevelLightWallsAdd(piece, (const float (*)[3][3])s_walls, skins, s_count) == MOTECH_OK, "the walls are taken");
    s_count = 0;
}

/** Adds the bottom and the top of a slab. */
static void slab_give(uint32_t piece, float x, float z, float wide, float deep, float low) {
    flat_add(x, z, wide, deep, low, false);
    flat_add(x, z, wide, deep, low + 50.0f, true);
    piece_give(piece);
}

/** Puts a level of some pieces without walls on screen. */
static void level_show(uint32_t pieces) {
    const Pack_LightProfile profile = {0};
    Pack_BakedLight bake = {.exposure = 1.0f, .ceiling = 1.0f, .piece_count = pieces, .light_scale = 1.0f};
    bake.pieces = calloc(pieces, sizeof *bake.pieces);
    bake.light = (Pack_Image){.width = 1, .height = 1};
    bake.light.rgba = calloc(1, 4);
    bake.visibility = (Pack_Image){.width = 1, .height = 1};
    bake.visibility.rgba = calloc(1, 4);
    bake.air = (Pack_LightProbes){.step = {1.0f, 1.0f, 1.0f}, .count = {1, 1, 1}, .sky_scale = 1.0f, .bounce_scale = 1.0f};
    bake.air.probes = calloc(37, 1);
    Test_Check(bake.pieces && bake.light.rgba && bake.visibility.rgba && bake.air.probes, "memory for a small bake");
    R_LevelLight *light = nullptr;
    Test_Check(R_LevelLightMake(0, &profile, &bake, &light) == MOTECH_OK, "the light of a level is made");
    R_LevelLightShow(light);
}

/** Lets a frame begin and gives the platforms. */
static const R_LevelHangs *frame_hangs(void) {
    Test_Check(R_LevelLightHangsFollow() == MOTECH_OK, "a frame looks for platforms");
    return &R_LevelLightGet()->hangs;
}

/** The whole made level. */
static void test_platforms(void) {
    level_show(PIECES);
    flat_add(-2000.0f, -2000.0f, 4000.0f, 4000.0f, 0.0f, true);
    piece_give(FLOOR);
    /* The platform of Basic Training: two slabs side by side, 6.1 metres over the floor. */
    slab_give(SLAB, -256.0f, 307.0f, 307.0f, 307.0f, 307.0f);
    slab_give(SLAB_BESIDE, -256.0f, 614.0f, 307.0f, 307.0f, 307.0f);
    /* It leans on a wall with its long side, and two more walls close its ends. */
    slab_give(WALKWAY, 1000.0f, -1000.0f, 200.0f, 200.0f, 400.0f);
    slab_give(STEP, -1000.0f, -1000.0f, 200.0f, 200.0f, 20.0f);
    upright_add(1200.0f, -1000.0f, 1200.0f, -800.0f, 0.0f, 800.0f);
    upright_add(1000.0f, -1000.0f, 1200.0f, -1000.0f, 0.0f, 800.0f);
    upright_add(1000.0f, -800.0f, 1200.0f, -800.0f, 0.0f, 800.0f);
    piece_give(WALL);
    upright_add(-1500.0f, 1000.0f, -1100.0f, 1000.0f, 0.0f, 300.0f);
    upright_add(-1500.0f, 1400.0f, -1100.0f, 1400.0f, 0.0f, 300.0f);
    upright_add(-1500.0f, 1000.0f, -1500.0f, 1400.0f, 0.0f, 300.0f);
    upright_add(-1100.0f, 1000.0f, -1100.0f, 1400.0f, 0.0f, 300.0f);
    piece_give(ROOM);
    Test_Check(frame_hangs()->count == 0, "a level that still grows has no platform yet");
    slab_give(ROOF, -1500.0f, 1000.0f, 400.0f, 400.0f, 300.0f);

    const R_LevelHangs *hangs = frame_hangs();
    Test_Check(hangs->count == 2, "the platform and the walkway hang");
    Test_Check(hangs->of[SLAB - 1] != 0 && hangs->of[SLAB - 1] == hangs->of[SLAB_BESIDE - 1], "slabs that touch are one platform");
    Test_Check(hangs->of[WALKWAY - 1] != 0 && hangs->of[WALKWAY - 1] != hangs->of[SLAB - 1], "the walkway is another one");
    Test_Check(fabsf(hangs->drops[hangs->of[SLAB - 1] - 1u] - 307.0f) < 0.5f, "the floor lies 6.1 metres under the platform");
    Test_Check(hangs->of[STEP - 1] == 0, "a step on the floor has no air under it");
    Test_Check(hangs->of[ROOF - 1] == 0, "the ceiling of a closed room is no platform");
    Test_Check(hangs->of[FLOOR - 1] == 0 && hangs->of[WALL - 1] == 0 && hangs->of[ROOM - 1] == 0, "nor are the floor and the walls");
    const uint32_t *const kept = hangs->of;
    Test_Check(frame_hangs()->of == kept, "a level that stays the same is searched once");
}

/** A piece that no view ever loads does not keep the platforms away for good. */
static void test_missing_piece(void) {
    level_show(3);
    flat_add(-2000.0f, -2000.0f, 4000.0f, 4000.0f, 0.0f, true);
    piece_give(1);
    slab_give(2, 0.0f, 0.0f, 300.0f, 300.0f, 300.0f);
    Test_Check(frame_hangs()->count == 0, "the first frame waits for the last piece");
    Test_Check(frame_hangs()->count == 1, "a frame that brought none looks at those that are there");
    /* The last piece is a higher floor right under the slab. */
    flat_add(-2000.0f, -2000.0f, 4000.0f, 4000.0f, 290.0f, true);
    piece_give(3);
    Test_Check(frame_hangs()->count == 0, "and a new piece is looked at too");
}

int main(void) {
    test_platforms();
    test_missing_piece();
    R_LevelLightClear();
    R_LevelLightSweep();
    return EXIT_SUCCESS;
}
