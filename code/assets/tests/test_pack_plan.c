/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The plan of an arena: a low floor, a high floor, a pool, a ceiling that is not drawn and clear ground. */
#include "assets/pack_plan.h"

#include "../../../tests/test_check.h"

/** The pixel over a place of the arena, which spans 0 to 8 metres in x and in z inside a margin of 4 pixels. */
static const uint8_t *at(const uint8_t *rgba, int x, int z) {
    return rgba + (size_t)4 * (size_t)((4 + z * 15) * PACK_PLAN_SIDE + 4 + x * 15);
}

/**
 * Runs the plan checks.
 * @return 0 when every check passed.
 */
int main(void) {
    /* Quads as x0, z0, x1, z1, height. The last one faces down. */
    static const struct {
        float x0, z0, x1, z1, y;
        uint16_t surface;
    } quads[] = {{0, 0, 4, 4, 0, 0}, {4, 0, 8, 4, 2, 0}, {0, 4, 4, 8, -1, 1}, {4, 4, 8, 8, 0, 0}, {0, 0, 8, 8, 5, 0}};
    enum { QUADS = sizeof quads / sizeof quads[0] };
    static float verts[QUADS * 4][3];
    static uint32_t tris[QUADS * 2][3];
    static uint16_t surface[QUADS * 2];
    static Pack_Surface surfaces[] = {{.solid = true}, {.wet = true, .water_y = 0.0f}};
    static uint8_t rgba[PACK_PLAN_SIDE * PACK_PLAN_SIDE * 4];

    for (uint32_t q = 0; q < QUADS; q++) {
        const float corner[4][2] = {{quads[q].x0, quads[q].z0}, {quads[q].x0, quads[q].z1}, {quads[q].x1, quads[q].z1},
                                    {quads[q].x1, quads[q].z0}};
        for (int k = 0; k < 4; k++) {
            verts[q * 4 + k][0] = corner[k][0];
            verts[q * 4 + k][1] = quads[q].y;
            verts[q * 4 + k][2] = corner[k][1];
        }
        const bool down = q == QUADS - 1;
        for (uint32_t h = 0; h < 2; h++) {
            tris[q * 2 + h][0] = q * 4;
            tris[q * 2 + h][1] = q * 4 + (down ? 2 + h : 1 + h);
            tris[q * 2 + h][2] = q * 4 + (down ? 1 + h : 2 + h);
            surface[q * 2 + h] = quads[q].surface;
        }
    }
    Pack_ArenaFile file = {.surfaces = surfaces,
                           .surface_count = 2,
                           .solid = {.verts = verts, .vert_count = QUADS * 4, .tris = tris, .surface = surface,
                                     .tri_count = QUADS * 2}};
    Test_Check(Pack_PlanDraw(&file, rgba, sizeof rgba - 1) == MOTECH_ERR_INVALID, "a small buffer is refused");
    Test_Check(Pack_PlanDraw(&file, rgba, sizeof rgba) == MOTECH_OK, "the plan is drawn");
    Test_Check(at(rgba, 2, 2)[3] == 255 && at(rgba, 6, 2)[0] > at(rgba, 2, 2)[0], "the higher floor is lighter");
    Test_Check(at(rgba, 2, 6)[2] == 255 && at(rgba, 2, 6)[0] < at(rgba, 2, 6)[2], "water is blue");
    Test_Check(at(rgba, 6, 6)[0] == at(rgba, 2, 2)[0], "a face that looks down hides no floor");
    Test_Check(rgba[3] == 0, "the margin is clear");
    file.solid.tri_count = 0;
    Test_Check(Pack_PlanDraw(&file, rgba, sizeof rgba) == MOTECH_OK && at(rgba, 2, 2)[3] == 0, "no floor, no picture");
    return 0;
}
