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

int main(void) {
    const Pack_ArenaFile file = {.surfaces = s_surfaces,
                                 .surface_count = 3,
                                 .solid = {.verts = s_verts, .vert_count = 10, .tris = s_tris, .surface = s_surface,
                                           .tri_count = 7}};
    LevelMesh *mesh = nullptr;
    CHECK(LevelMesh_Create(&file, &mesh) == MOTECH_OK);
    if (!mesh) return 1;

    const float low[3] = {-1000, -1000, -1000}, high[3] = {1000, 1000, 1000};
    uint32_t found[64];
    const size_t solid = LevelMesh_Query(mesh, low, high, false, found, 64);
    CHECK(solid == 6);
    const size_t all = LevelMesh_Query(mesh, low, high, true, found, 64);
    CHECK(all > solid && all <= 64);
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
    CHECK(south == 2 && north == 2 && other == 0);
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
