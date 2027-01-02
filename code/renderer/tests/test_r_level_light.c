/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The walls that hold the light of a level off a body. A search tree finds them, so every line is compared with a test of all
 * walls one after the other. The defects this guards against are a wall that the tree misses, a wall that took the look of
 * another one, and a line that costs as much as the level is large. Eight views under Dynamic lighting then fell from 60
 * pictures a second to 5. A level of many small pieces had that cost again, since each line asked every piece. */
#include "renderer/r_level_light.h"

#include "test_check.h"

#include <math.h>
#include <string.h>

enum { PIECES = 12, PIECE_WALLS = 250, WALLS = PIECES * PIECE_WALLS, LINES = 200 };
/* The same walls in many small pieces, as the props of an arena are. */
enum { PROPS = 250, PROP_WALLS = WALLS / PROPS };

static float s_walls[WALLS][3][3];
static R_WallSkin s_skins[WALLS];

/** Draws the next number from 0 up to 1, the same ones in every run. */
static float drawn(void) {
    static uint32_t state = 7;
    state = state * 1664525u + 1013904223u;
    return (float)(state >> 8u) / 16777216.0f;
}

/** Draws a place in a level of a common size. */
static void place_draw(float place[3]) {
    for (int k = 0; k < 3; ++k)
        place[k] = (drawn() - 0.5f) * 6000.0f;
}

/**
 * Draws walls, some of them flat along an axis as floors are, each with a paint that tells its number.
 * @param spread How far the corners of a wall stand apart at most.
 */
static void walls_draw(float spread) {
    for (int i = 0; i < WALLS; ++i) {
        place_draw(s_walls[i][0]);
        const int flat = i % 4;
        for (int c = 1; c < 3; ++c)
            for (int k = 0; k < 3; ++k)
                s_walls[i][c][k] = s_walls[i][0][k] + (k == flat ? 0.0f : (drawn() - 0.5f) * spread);
        s_skins[i] = (R_WallSkin){.paint = {(float)i, 0.0f, 0.0f}, .known = true};
    }
}

/** Moves the walls of each prop to one place, so a prop is small beside the level. */
static void props_gather(void) {
    for (int i = 0; i < WALLS; ++i) {
        const float *place = s_walls[i - i % PROP_WALLS][0];
        float way[3];
        for (int k = 0; k < 3; ++k)
            way[k] = place[k] - s_walls[i][0][k] + (i % PROP_WALLS ? (drawn() - 0.5f) * 200.0f : 0.0f);
        for (int c = 0; c < 3; ++c)
            for (int k = 0; k < 3; ++k)
                s_walls[i][c][k] += way[k];
    }
}

/** Puts a level without walls on screen whose bake holds some pieces and images of one texel. */
static const R_LevelLight *level_show(uint32_t pieces) {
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
    return R_LevelLightGet();
}

/** Hands the walls of one piece over. */
static void piece_add(uint32_t piece, size_t walls) {
    const size_t first = (size_t)piece * walls;
    Test_Check(R_LevelLightWallsAdd(piece + 1u, (const float (*)[3][3])s_walls + first, s_skins + first, walls) == MOTECH_OK,
               "the walls of a piece are taken");
}

/** Finds the nearest of the first walls on a line by a test of each one, as a share of the line from first up to last. */
static float each_meet(int walls, const float from[3], const float to[3], float first, float last, int *wall) {
    const MoTechVec3 along = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    float nearest = last;
    for (int i = 0; i < walls; ++i) {
        const float (*c)[3] = (const float (*)[3])s_walls[i];
        const MoTechVec3 e1 = {c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2]};
        const MoTechVec3 e2 = {c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2]};
        const MoTechVec3 s = {from[0] - c[0][0], from[1] - c[0][1], from[2] - c[0][2]};
        const MoTechVec3 p = motech_vec3_cross(along, e2), q = motech_vec3_cross(s, e1);
        const float det = motech_vec3_dot(e1, p);
        if (fabsf(det) < 1e-6f)
            continue;
        const float u = motech_vec3_dot(s, p) / det, v = motech_vec3_dot(along, q) / det, t = motech_vec3_dot(e2, q) / det;
        if (u >= 0.0f && u <= 1.0f && v >= 0.0f && u + v <= 1.0f && t > first && t < nearest) {
            nearest = t;
            *wall = i;
        }
    }
    return nearest;
}

/** Compares lines through the level with a test of each of its first walls: lines of any way, along an axis and from a sun. */
static void lines_compare(const R_LevelLight *level, int walls, int lines) {
    int blocked = 0, seen = 0;
    for (int i = 0; i < lines; ++i) {
        float from[3], to[3];
        place_draw(from);
        place_draw(to);
        if (i % 4 == 1)
            to[0] = from[0], to[2] = from[2];
        if (i % 4 == 2)
            from[1] = 20000.0f;
        const float way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
        const float length = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        const float near_end = 5.0f / length;
        int wall = -1;
        const bool held = each_meet(walls, from, to, near_end, 1.0f - near_end, &wall) < 1.0f - near_end;
        Test_Check(R_LevelLightBlocked(level, from, to) == held, "the tree holds a line off where a wall does");
        uint32_t before = (uint32_t)(i * 7) % (uint32_t)(walls + 40); /* any wall, none and some past the last */
        const uint32_t given = before;
        Test_Check(R_LevelLightBlockedAgain(level, from, to, &before) == held, "a wall of an older line changes no answer");
        Test_Check(held ? before > 0 && before <= (uint32_t)walls : before == given, "the wall that holds the line off is kept");
        Test_Check(R_LevelLightBlockedAgain(level, from, to, &before) == held, "and it gives the same answer again");
        blocked += held;

        const float ahead[3] = {way[0] / length, way[1] / length, way[2] / length};
        const float end[3] = {from[0] + ahead[0] * 3000.0f, from[1] + ahead[1] * 3000.0f, from[2] + ahead[2] * 3000.0f};
        const float share = each_meet(walls, from, end, 0.0f, 1.0f, &wall);
        const R_LevelLook look = R_LevelLightLook(level, from, ahead, 3000.0f);
        Test_Check(look.met == (share < 1.0f) && fabsf(look.distance - share * 3000.0f) < 0.1f, "a look ends at the nearest wall");
        Test_Check(!look.met || look.paint[0] == (float)wall, "and shows the paint of that wall");
        seen += look.met;
    }
    Test_Check(blocked > lines / 20 && blocked < lines && seen > lines / 20, "the lines meet walls and miss them");
}

/**
 * Counts the walls that one open line is tested against: each wall in turn stands across the line, in memory alone, and the line
 * is held off only when the walk reads that wall.
 */
static int walls_read(const R_LevelLight *level) {
    float from[3], to[3];
    do {
        place_draw(from);
        place_draw(to);
    } while (R_LevelLightBlocked(level, from, to));
    int main_axis = 0, read = 0;
    for (int k = 1; k < 3; ++k)
        main_axis = fabsf(to[k] - from[k]) > fabsf(to[main_axis] - from[main_axis]) ? k : main_axis;
    static const float around[3][2] = {{100.0f, 0.0f}, {0.0f, 100.0f}, {-100.0f, -100.0f}};
    float across[3][3];
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k) {
            const int side = (k + 2 - main_axis) % 3; /* 2 along the line, 0 and 1 across it */
            across[c][k] = (from[k] + to[k]) * 0.5f + (side == 2 ? 0.0f : around[c][side]);
        }
    for (size_t i = 0; i < level->wall_count; ++i) {
        float own[3][3];
        memcpy(own, level->walls[i], sizeof own);
        memcpy(level->walls[i], across, sizeof across);
        read += R_LevelLightBlocked(level, from, to);
        memcpy(level->walls[i], own, sizeof own);
    }
    return read;
}

/** Hands every piece over but those before one. */
static void pieces_add(uint32_t first) {
    for (uint32_t piece = first; piece < PIECES; ++piece)
        piece_add(piece, PIECE_WALLS);
}

/**
 * Counts the pieces that one open line asks: the first box of each piece in turn grows over the whole level and holds one wall
 * that stands across the line, in memory alone, and the line is held off only when the walk reads that box.
 */
static int pieces_read(const R_LevelLight *level) {
    float from[3], to[3];
    do {
        place_draw(from);
        place_draw(to);
    } while (R_LevelLightBlocked(level, from, to));
    int main_axis = 0, read = 0;
    for (int k = 1; k < 3; ++k)
        main_axis = fabsf(to[k] - from[k]) > fabsf(to[main_axis] - from[main_axis]) ? k : main_axis;
    static const float around[3][2] = {{100.0f, 0.0f}, {0.0f, 100.0f}, {-100.0f, -100.0f}};
    for (size_t b = 0; b < level->box_count; b = level->boxes[b].next) {
        R_WallBox *root = &level->boxes[b];
        const R_WallBox kept = *root;
        float own[3][3];
        memcpy(own, level->walls[root->first], sizeof own);
        root->count = 1;
        for (int k = 0; k < 3; ++k) {
            root->low[k] = -1.0e6f;
            root->high[k] = 1.0e6f;
            const int side = (k + 2 - main_axis) % 3; /* 2 along the line, 0 and 1 across it */
            for (int c = 0; c < 3; ++c)
                level->walls[root->first][c][k] = (from[k] + to[k]) * 0.5f + (side == 2 ? 0.0f : around[c][side]);
        }
        read += R_LevelLightBlocked(level, from, to);
        memcpy(level->walls[root->first], own, sizeof own);
        *root = kept;
    }
    return read;
}

/** A level of many small pieces: the same answers with and without the tree over them, and few pieces asked with it. */
static void test_props(void) {
    walls_draw(900.0f); /* large enough that half of the props hold some of the lines off */
    props_gather();
    const R_LevelLight *level = level_show(PROPS);
    for (uint32_t piece = 0; piece < PROPS / 2; ++piece)
        piece_add(piece, PROP_WALLS);
    Test_Check(level->top_count == 0, "no frame has begun");
    lines_compare(level, WALLS / 2, LINES / 4);
    Test_Check(R_LevelLightWallsFollow() == MOTECH_OK && level->topped == level->box_count, "a frame takes the pieces in");
    Test_Check(level->top_count == PROPS / 2 * 2 - 1, "one box for each piece and one over each two");
    lines_compare(level, WALLS / 2, LINES / 4);

    for (uint32_t piece = PROPS / 2; piece < PROPS; ++piece)
        piece_add(piece, PROP_WALLS);
    Test_Check(level->topped < level->box_count, "the later pieces wait for a frame");
    lines_compare(level, WALLS, LINES / 4); /* and every line finds them all the same */
    Test_Check(R_LevelLightWallsFollow() == MOTECH_OK && level->top_count == PROPS * 2 - 1, "the next frame takes them in too");
    lines_compare(level, WALLS, LINES / 4);
    const size_t tops = level->top_count;
    Test_Check(R_LevelLightWallsFollow() == MOTECH_OK && level->top_count == tops, "a frame without new pieces changes nothing");
    const int read = pieces_read(level);
    Test_Check(read < PROPS / 4, "a line asks the pieces near it and not all of them");
}

/** Two walls at one place in two pieces: a look shows the one that was handed over first, in any order of the walk. */
static void test_tie(void) {
    for (int turn = 0; turn < 2; ++turn) {
        const R_LevelLight *level = level_show(2);
        for (int i = 0; i < 2; ++i) {
            static const float wall[3][3] = {{-50.0f, -50.0f, 0.0f}, {50.0f, -50.0f, 0.0f}, {0.0f, 50.0f, 0.0f}};
            static const float aside[3][3] = {{900.0f, 400.0f, 0.0f}, {900.0f, 409.0f, 0.0f}, {900.0f, 400.0f, 9.0f}};
            memcpy(s_walls[i * 2], wall, sizeof wall);
            memcpy(s_walls[i * 2 + 1], aside, sizeof aside);
            s_walls[i * 2 + 1][0][0] = i == turn ? 900.0f : -900.0f; /* puts either piece first in the tree */
            piece_add((uint32_t)i, 2);
        }
        Test_Check(R_LevelLightWallsFollow() == MOTECH_OK, "a frame takes both in");
        const R_LevelLook look = R_LevelLightLook(level, (const float[3]){0.0f, 0.0f, 100.0f}, (const float[3]){0.0f, 0.0f, -1.0f}, 300.0f);
        Test_Check(look.met && look.paint[0] == s_skins[0].paint[0], "the first wall at a place counts");
    }
}

int main(void) {
    walls_draw(2000.0f);
    Test_Check(R_LevelLightWallsFollow() == MOTECH_OK, "no level has nothing to follow");
    const R_LevelLight *level = level_show(PIECES);
    static const float low[3] = {0.0f, -900.0f, 0.0f}, high[3] = {0.0f, 900.0f, 0.0f};
    Test_Check(!R_LevelLightBlocked(level, low, high) && !R_LevelLightBlocked(nullptr, low, high), "no walls hold nothing off");
    /* The pieces come one by one as the views reach them, and each line sees those that are there. */
    piece_add(0, PIECE_WALLS);
    lines_compare(level, PIECE_WALLS, LINES);
    pieces_add(1);
    Test_Check(level->box_count > PIECES && level->box_count <= level->wall_count, "no more boxes than walls");
    lines_compare(level, WALLS, LINES);
    Test_Check(R_LevelLightWallsFollow() == MOTECH_OK, "a frame takes the pieces in");
    lines_compare(level, WALLS, LINES);

    walls_draw(300.0f); /* walls of the size a level has */
    level = level_show(PIECES);
    pieces_add(0);
    const int read = walls_read(level);
    Test_Check(read > 0 && read < WALLS / 4, "a line is tested against the walls near it and not against all of them");
    test_props();
    test_tie();
    R_LevelLightClear();
    R_LevelLightSweep();
    return EXIT_SUCCESS;
}
