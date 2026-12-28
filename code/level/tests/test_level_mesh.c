/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The arena mesh: which edges of a floor get a wall, what a query gives and what blocks a line of sight. */
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700 /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include "../../assets/tests/pack_fixture.h"
#include "level/level_mesh.h"
#include "motech/status.h"

/* Metres. A floor of 4 by 4 at height 0, a wall on its x = 0 side, a lower floor past its x = 4 side, and a sheet of
 * a surface that is not solid. The z sides drop into nothing. Half of the wall is a ladder. */
static float s_verts[][3] = {{0, 0, 0},   {4, 0, 0},  {4, 0, 4},  {0, 0, 4},  {0, 2, 0},  {0, 2, 4},
                             {4, -2, -1}, {8, -2, -1}, {8, -2, 5}, {4, -2, 5}};
static uint32_t s_tris[][3] = {{0, 2, 1}, {0, 3, 2}, {0, 4, 5}, {0, 5, 3}, {6, 8, 7}, {6, 9, 8}, {1, 2, 4}};
static uint16_t s_surface[] = {0, 0, 0, 2, 0, 0, 1};
static Pack_Surface s_surfaces[] = {{.solid = true}, {.solid = false}, {.solid = true, .climb = true}};

/* Metres: a floor of 4 by 4 at 0, and past its x = 4 side a bank of 63 degrees down to a bed at -4. */
static float s_bank_verts[][3] = {{0, 0, 0},  {4, 0, 0},  {4, 0, 4},  {0, 0, 4},
                                  {6, -4, 0}, {6, -4, 4}, {10, -4, 0}, {10, -4, 4}};
static uint32_t s_bank_tris[][3] = {{0, 2, 1}, {0, 3, 2}, {1, 2, 5}, {1, 5, 4}, {4, 5, 7}, {4, 7, 6}};

/* The walls on the x = 4 edge of the floor over a bank whose water stands at a height. */
static int walls_over_bank(bool wet, float water_y) {
    static uint16_t surface[] = {0, 0, 1, 1, 1, 1};
    Pack_Surface surfaces[] = {{.solid = true}, {.solid = true, .wet = wet, .water_y = water_y}};
    const Pack_ArenaFile file = {.surfaces = surfaces,
                                 .surface_count = 2,
                                 .solid = {.verts = s_bank_verts, .vert_count = 8, .tris = s_bank_tris,
                                           .surface = surface, .tri_count = 6}};
    LevelMesh *mesh = nullptr;
    CHECK(LevelMesh_Create(&file, &mesh) == MOTECH_OK);
    if (!mesh) return -1;
    const float low[3] = {199, 1, 50}, high[3] = {201, 100, 150};
    uint32_t found[8];
    const int walls = (int)LevelMesh_Query(mesh, low, high, true, found, 8);
    LevelMesh_Destroy(mesh);
    return walls;
}

/* The walls between a floor and one that lies higher by some metres, with no riser of its own between them. */
static int walls_at_step(float rise) {
    float verts[][3] = {{0, 0, 0}, {4, 0, 0}, {4, 0, 4}, {0, 0, 4}, {4, rise, -1}, {8, rise, -1}, {8, rise, 5}, {4, rise, 5}};
    static uint32_t tris[][3] = {{0, 2, 1}, {0, 3, 2}, {4, 6, 5}, {4, 7, 6}};
    static uint16_t surface[] = {0, 0, 0, 0};
    static Pack_Surface surfaces[] = {{.solid = true}};
    const Pack_ArenaFile file = {.surfaces = surfaces,
                                 .surface_count = 1,
                                 .solid = {.verts = verts, .vert_count = 8, .tris = tris, .surface = surface, .tri_count = 4}};
    LevelMesh *mesh = nullptr;
    CHECK(LevelMesh_Create(&file, &mesh) == MOTECH_OK);
    if (!mesh) return -1;
    const float low[3] = {199, 1, 50}, high[3] = {200, 100, 150};
    uint32_t found[32];
    const size_t count = LevelMesh_Query(mesh, low, high, true, found, 32);
    int walls = 0;
    for (size_t i = 0; i < count && i < 32; ++i) walls += LevelMesh_Triangle(mesh, found[i])->wall;
    LevelMesh_Destroy(mesh);
    return walls;
}

/* The top in units of the wall on the z = 0 edge of a floor at 0, at an x, under a floor at a height that covers x from
 * 0 to 200 units on both sides of that edge. */
static float wall_top(float height, float x) {
    float verts[][3] = {{0, 0, 0}, {8, 0, 0}, {8, 0, 4}, {0, 0, 4}, {0, height, -4}, {4, height, -4}, {4, height, 4}, {0, height, 4}};
    static uint32_t tris[][3] = {{0, 2, 1}, {0, 3, 2}, {4, 6, 5}, {4, 7, 6}};
    static uint16_t surface[] = {0, 0, 0, 0};
    static Pack_Surface surfaces[] = {{.solid = true}};
    const Pack_ArenaFile file = {.surfaces = surfaces,
                                 .surface_count = 1,
                                 .solid = {.verts = verts, .vert_count = 8, .tris = tris, .surface = surface, .tri_count = 4}};
    LevelMesh *mesh = nullptr;
    CHECK(LevelMesh_Create(&file, &mesh) == MOTECH_OK);
    if (!mesh) return -1.0f;
    const float low[3] = {x - 1, 1, -1}, high[3] = {x + 1, 140, 1};
    uint32_t found[16];
    const size_t count = LevelMesh_Query(mesh, low, high, true, found, 16);
    float top = 0.0f;
    for (size_t i = 0; i < count && i < 16; ++i) {
        const LevelTriangle *tri = LevelMesh_Triangle(mesh, found[i]);
        for (int c = 0; tri->wall && c < 3; ++c) top = fmaxf(top, tri->v[c][1]);
    }
    LevelMesh_Destroy(mesh);
    return top;
}

int main(void) {
    /* A bank into water is open from its top, wherever the water begins on it. A dry one stays shut. */
    CHECK(walls_over_bank(true, 1.0f) == 0);
    CHECK(walls_over_bank(true, -1.0f) == 0);
    CHECK(walls_over_bank(true, -3.5f) == 0);
    CHECK(walls_over_bank(false, 0.0f) > 0);
    /* A fighter steps up 0.6144 m, so a floor within it needs no wall and a higher one does. */
    CHECK(walls_at_step(0.5f) == 0);
    CHECK(walls_at_step(0.7f) > 0);
    /* A wall of a lower floor ends under the floor over it, and stays whole where that floor does not reach. */
    CHECK(wall_top(3.0f, 50.0f) > 149.0f && wall_top(3.0f, 50.0f) < 151.0f);
    CHECK(wall_top(3.0f, 350.0f) == 200.0f);
    CHECK(wall_top(5.0f, 50.0f) == 200.0f);

    const Pack_ArenaFile file = {.surfaces = s_surfaces,
                                 .surface_count = 3,
                                 .solid = {.verts = s_verts, .vert_count = 10, .tris = s_tris, .surface = s_surface,
                                           .tri_count = 7}};
    LevelMesh *mesh = nullptr;
    CHECK(LevelMesh_Create(&file, &mesh) == MOTECH_OK);
    if (!mesh) return 1;

    const float low[3] = {-1000, -1000, -1000}, high[3] = {1000, 1000, 1000};
    uint32_t found[256];
    const size_t solid = LevelMesh_Query(mesh, low, high, false, found, 256);
    CHECK(solid == 6);
    const size_t all = LevelMesh_Query(mesh, low, high, true, found, 256);
    CHECK(all > solid && all <= 256);
    for (size_t i = 1; i < all; ++i) CHECK(found[i] > found[i - 1]);
    uint32_t first[1];
    CHECK(LevelMesh_Query(mesh, low, high, true, first, 1) == all && first[0] == found[0]);

    /* The upper floor spans 0 to 200 units. Its z sides are walled, its walled and its drop side are not. */
    int south = 0, north = 0, other = 0;
    for (size_t i = 0; i < all; ++i) {
        const LevelTriangle *tri = LevelMesh_Triangle(mesh, found[i]);
        if (!tri->wall || tri->v[0][1] < -1.0f) continue;
        if (tri->normal[2] > 0.9f && tri->v[0][2] == 0.0f) ++south;
        else if (tri->normal[2] < -0.9f && tri->v[0][2] == 200.0f) ++north;
        else ++other;
    }
    CHECK(south == 16 && north == 16 && other == 0); /* two triangles for each half metre */
    int climbs = 0;
    for (size_t i = 0; i < all; ++i) {
        const LevelTriangle *tri = LevelMesh_Triangle(mesh, found[i]);
        CHECK(!tri->climb || (tri->surface == 2 && !tri->wall));
        climbs += tri->climb;
    }
    CHECK(climbs == 1);

    const float over[3] = {120, 50, 90}, under[3] = {120, -50, 90};
    CHECK(LevelMesh_Blocked(mesh, over, under) && LevelMesh_Blocked(mesh, under, over));
    /* A wall on an open edge is not seen. */
    const float inside[3] = {100, 50, 10}, outside[3] = {100, 50, -100};
    CHECK(!LevelMesh_Blocked(mesh, inside, outside));
    LevelMesh_Destroy(mesh);
    return failures != 0;
}
