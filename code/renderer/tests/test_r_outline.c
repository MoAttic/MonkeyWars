/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the outline of a preview: what its triangles cover in the picture reads as covered and what lies beside them as open,
 * whichever way round they lie; the mask is the same for a bay anywhere in a picture of any shape and has square cells; and a
 * body behind the eye, or none, covers nothing. */
#include "renderer/r_outline.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

static const uint32_t quad[6] = {0, 1, 2, 0, 2, 3};
static const uint32_t turned[6] = {2, 1, 0, 3, 2, 0};

/* An outline as the shader reads it. */
typedef struct {
    float place[16];
    float cells[R_OUTLINE_CELLS][R_OUTLINE_CELLS];
} Read;
static_assert(sizeof(Read) == R_OUTLINE_ROWS * sizeof(MoTechLightRow), "the outline is read whole");

/* A matrix that looks along -z from a bay whose middle stands at x and y of clip space, in a picture of this width to height. */
static void look(float view[16], float zoom, float shape, float x, float y) {
    memset(view, 0, 16 * sizeof *view);
    view[0] = zoom / shape;
    view[5] = zoom;
    view[8] = -x;
    view[9] = -y;
    view[10] = -1.0f;
    view[11] = -1.0f;
    view[14] = -2.0f;
}

/* The corners of an upright rectangle at the depth z. */
static void stand(R_Vertex corners[4], float left, float low, float right, float high, float z) {
    const float at[4][3] = {{left, low, z}, {right, low, z}, {right, high, z}, {left, high, z}};
    memset(corners, 0, 4 * sizeof *corners);
    for (int i = 0; i < 4; ++i)
        memcpy(corners[i].position, at[i], sizeof at[i]);
}

static void draw(const float view[16], const R_OutlinePart *parts, Read *out) {
    static MoTechLightRow rows[R_OUTLINE_ROWS];
    R_OutlineDraw(view, parts, rows);
    memcpy(out, rows, sizeof *out);
}

/* Where a place falls in the cells, as the shader finds it. */
static void cell_of(const Read *read, float x, float y, float z, float cell[2]) {
    float sum[3];
    for (size_t i = 0; i < 3; ++i)
        sum[i] = read->place[4 * i] * x + read->place[4 * i + 1] * y + read->place[4 * i + 2] * z + read->place[4 * i + 3];
    cell[0] = sum[0] / sum[2];
    cell[1] = sum[1] / sum[2];
}

/* The coverage of the cell that a place falls in. */
static float covered(const Read *read, float x, float y, float z) {
    float cell[2];
    cell_of(read, x, y, z, cell);
    Test_Check(cell[0] >= 0.0f && cell[0] < (float)R_OUTLINE_CELLS && cell[1] >= 0.0f && cell[1] < (float)R_OUTLINE_CELLS,
               "the mask holds the body and what is beside it");
    return read->cells[(int)cell[1]][(int)cell[0]];
}

static void check_cover(void) {
    static const float bays[4][4] = {{1.0f, 1.0f, 0.0f, 0.0f}, {5.0f, 0.75f, -0.7f, 0.5f}, {5.0f, 1.78f, -0.7f, 0.5f},
                                     {5.0f, 2.37f, 0.8f, 0.5f}};
    static Read read, first;
    R_Vertex corners[2][4];
    /* Two parts that overlap, one of them turned away from the eye. */
    stand(corners[0], -0.8f, -0.8f, 0.2f, 0.4f, -2.0f);
    stand(corners[1], 0.0f, -0.8f, 0.8f, 0.4f, -2.0f);
    const R_OutlinePart back = {.vertices = corners[1], .indices = turned, .index_count = 6};
    const R_OutlinePart front = {.next = &back, .vertices = corners[0], .indices = quad, .index_count = 6};
    for (int i = 0; i < 4; ++i) {
        float view[16], from[2], to[2];
        look(view, bays[i][0], bays[i][1], bays[i][2], bays[i][3]);
        draw(view, &front, &read);
        Test_Check(covered(&read, 0.0f, 0.0f, -2.0f) == 1.0f && covered(&read, 0.5f, -0.4f, -2.0f) == 1.0f,
                   "the inside is covered, also where a part turns away");
        Test_Check(covered(&read, 0.0f, 0.5f, -2.0f) == 0.0f && covered(&read, 0.9f, 0.0f, -2.0f) == 0.0f,
                   "the background is open");
        const float edge = covered(&read, 0.0f, 0.4f, -2.0f);
        Test_Check(edge > 0.0f && edge < 1.0f, "the edge is soft");
        cell_of(&read, 0.0f, 0.0f, -2.0f, from);
        cell_of(&read, 0.1f, 0.1f, -2.0f, to);
        Test_Check(fabsf((to[0] - from[0]) - (to[1] - from[1])) < 1.0e-3f, "a cell is as wide as it is high");
        Test_Check(read.place[12] > 1.5f, "the reach leaves the soft edge of the mask");
        if (i == 0)
            first = read;
        float most = 0.0f;
        for (int y = 0; y < R_OUTLINE_CELLS; ++y)
            for (int x = 0; x < R_OUTLINE_CELLS; ++x)
                most = fmaxf(most, fabsf(read.cells[y][x] - first.cells[y][x]));
        Test_Check(most <= 0.25f && read.place[12] == first.place[12],
                   "a bay anywhere in a picture of any shape has the same mask");
    }
}

static void check_nothing(void) {
    static Read read;
    float view[16];
    R_Vertex corners[4];
    look(view, 1.0f, 1.0f, 0.0f, 0.0f);
    stand(corners, -0.5f, -0.5f, 0.5f, 0.5f, 2.0f);
    const R_OutlinePart behind = {.vertices = corners, .indices = quad, .index_count = 6};
    for (int i = 0; i < 2; ++i) {
        draw(view, i ? &behind : nullptr, &read);
        Test_Check(covered(&read, 0.0f, 0.0f, -2.0f) == 0.0f, "no body and one behind the eye cover nothing");
        for (int k = 0; k < 16; ++k)
            Test_Check(isfinite(read.place[k]), "and their mask still has a place");
    }
}

int main(void) {
    check_cover();
    check_nothing();
    return 0;
}
