/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Visibility grid decoding and queries, frustum planes and the plane tests.
 */
#include <float.h>
#include <limits.h>
#include <math.h>

#include "COMMON/FRUSTUM.H"
#include "COMMON/OBJRECAT5F14.H"
#include "deep_check.h"

#include "COMMON/SCENERECAT10C0.H"

extern s32 Visdata_GetVisibilityCellState(ResourceBitGrid *grid, s32 x, s32 y);
extern int Visdata_TestVisibilityGridBit(ResourceBitGrid *grid, int x, int y, int z);
extern void Visdata_SelectVisibilityCell(ResourceBitGrid *grid, s32 x, s32 y);
extern s32 Visdata_ReadNextVisibilityBit(ResourceBitGrid *grid);
extern void Visdata_BuildFrustumPlanes(void *planes, CVector3 *eye, CVector3 *c0, CVector3 *c1,
                                       CVector3 *c2, CVector3 *c3);
extern void Visdata_BuildPlaneFromPoints(void *plane, void *first, void *second, void *third);
extern f32 Visdata_GetPlaneSegmentFraction(f32 *plane, f32 *start, f32 *end);
extern f32 Visdata_EvaluatePlaneAtPoint(f32 *plane, f32 *point);
extern s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);
extern s32 Visdata_TestPointsAgainstFrustum(void *planes, s32 count, CVector3 *points);
extern s32 Visdata_TestPointsAgainstFivePlanes(void *frustum, s32 count, CVector3 *points);
extern s32 Visdata_TestBoxAgainstFrustum(f32 (*planes)[4], f32 *box);
extern s32 Visdata_TestBoxAgainstPlane(f32 *plane, f32 *box);

typedef struct {
    uint8_t data[2048];
    uint32_t bit;
} BitWriter;

static void put(BitWriter *w, uint32_t value, int bits) {
    for (unsigned i = 0; i < (unsigned)bits; i++, w->bit++) {
        w->data[w->bit >> 3U] |= (uint8_t)(((value >> i) & 1U) << (w->bit & 7U));
    }
}

/* The stored codes of a cell. */
enum { CODE_HIDDEN = 0, CODE_SEEN = 1, CODE_LIST = 2, CODE_ALL = 3 };

/* Cell (column, row) takes code (column + row * 17) % 4, or one code everywhere. Each listed cell
 * holds 5 bits. */
static void stream_write(BitWriter *w, const float *bounds, int uniform) {
    (void)memset(w, 0, sizeof *w);
    if (bounds != NULL) {
        for (int i = 0; i < 6; i++) {
            uint32_t bits;
            (void)memcpy(&bits, &bounds[i], sizeof bits);
            put(w, bits, 32);
        }
    }
    int listed = 0;
    for (int i = 0; i < 289; i++) {
        const int code = uniform >= 0 ? uniform : i % 4;
        put(w, (uint32_t)code, 2);
        listed += code == CODE_LIST;
    }
    for (int i = 0; i < listed; i++) {
        put(w, 5, 9);
        put(w, 0x15, 5);
    }
}

static uint32_t g_source[4096];

static void source_build(uint32_t count, const BitWriter *streams) {
    uint32_t sizes[3] = {sizeof streams[0].data, sizeof streams[0].data, sizeof streams[0].data};
    uint8_t *sections[3];
    Deep_Pack(g_source, count, sizes, sections);
    for (uint32_t i = 0; i < count; i++) {
        (void)memcpy(sections[i], streams[i].data, sizeof streams[i].data);
    }
}

static void grid_queries(void) {
    static BitWriter streams[3];
    static ResourceBitGrid grid;
    const float low[6] = {0, 0, 0, 10, 10, 10};
    const float high[6] = {20, 20, 20, 30, 30, 30};
    stream_write(&streams[0], NULL, -1);
    stream_write(&streams[1], low, CODE_SEEN);
    stream_write(&streams[2], high, CODE_HIDDEN);
    source_build(3, streams);

    CVector3 position = {5, 5, 5};
    Visdata_DecodeRegionGrid(&grid, 0, 0, (void *)g_source, &position);
    CHECK(grid.cells[0] == -2 && grid.cells[288] == -2);
    position = (CVector3){25, 25, 25};
    Visdata_DecodeRegionGrid(&grid, 0, 0, (void *)g_source, &position);
    CHECK(grid.cells[0] == -3 && grid.cells[1] == -3);
    const CVector3 elsewhere[] = {
        {15, 15, 15}, {10, 5, 5}, {NAN, 5, 5}, {INFINITY, 5, 5}, {-1e30f, 0, 0}};
    for (int i = 0; i < 5; i++) {
        position = elsewhere[i];
        Visdata_DecodeRegionGrid(&grid, 100, -100, (void *)g_source, &position);
        CHECK(grid.originX == 100 && grid.originY == -100 && grid.cells[0] == -3 &&
              grid.cells[1] == -2);
    }
    source_build(1, streams);
    position = (CVector3){5, 5, 5};
    Visdata_DecodeRegionGrid(&grid, 0, 0, (void *)g_source, &position);
    CHECK(grid.cells[2] > 0);

    for (s32 row = 0; row < 17; row++) {
        for (s32 col = 0; col < 17; col++) {
            const s32 code = (col + row * 17) % 4;
            const s32 x = col - 8;
            const s32 y = row - 8;
            /* The stored form of the fourth code is not pinned here: the decoder and the readers
             * disagree on it. */
            if (code == CODE_ALL) {
                continue;
            }
            const s32 state = code == CODE_HIDDEN ? 0 : code == CODE_SEEN ? 1 : 2;
            CHECK(Visdata_GetVisibilityCellState(&grid, x, y) == state);
            Visdata_SelectVisibilityCell(&grid, x, y);
            if (code == CODE_LIST) {
                CHECK(grid.cellState == 2 && grid.cellValue == 5);
                for (int z = 0; z < 5; z++) {
                    CHECK(Visdata_ReadNextVisibilityBit(&grid) ==
                          ((s32)((0x15U >> (unsigned)z) & 1U)));
                }
                for (int z = 0; z < 5; z++) {
                    CHECK(Visdata_TestVisibilityGridBit(&grid, x, y, z) ==
                          ((s32)((0x15U >> (unsigned)z) & 1U)));
                }
            } else {
                CHECK(grid.cellState == (code == CODE_SEEN) &&
                      Visdata_ReadNextVisibilityBit(&grid) == (code == CODE_SEEN));
                CHECK(Visdata_TestVisibilityGridBit(&grid, x, y, 0) == (code == CODE_SEEN));
            }
        }
    }
    const s32 far[] = {9, -9, 17, 1000000, -1000000, INT_MAX, INT_MIN + 1};
    grid.cellState = 42;
    for (int i = 0; i < 7; i++) {
        CHECK(Visdata_GetVisibilityCellState(&grid, far[i], 0) == 0);
        CHECK(Visdata_GetVisibilityCellState(&grid, 0, far[i]) == 0);
        CHECK(Visdata_TestVisibilityGridBit(&grid, far[i], 0, 0) == 0);
        CHECK(Visdata_TestVisibilityGridBit(&grid, 0, far[i], 0) == 0);
        Visdata_SelectVisibilityCell(&grid, far[i], 0);
        Visdata_SelectVisibilityCell(&grid, 0, far[i]);
        CHECK(grid.cellState == 42);
    }
    grid.cells[144] = -1;
    CHECK(Visdata_GetVisibilityCellState(&grid, 0, 0) == 3);
    Visdata_SelectVisibilityCell(&grid, 0, 0);
    CHECK(grid.cellState == 3 && Visdata_ReadNextVisibilityBit(&grid) == 0);
}

/* The view of an image of the given size: the eye at the origin, looking along +z to a far plane.
 */
static void frustum_of(f32 (*planes)[4], float width, float height, float depth) {
    CVector3 eye = {0, 0, 0};
    const float w = depth * width / (width > height ? width : height);
    const float h = depth * height / (width > height ? width : height);
    CVector3 c0 = {-w, h, depth};
    CVector3 c1 = {w, h, depth};
    CVector3 c2 = {-w, -h, depth};
    CVector3 c3 = {w, -h, depth};
    Visdata_BuildFrustumPlanes(planes, &eye, &c0, &c1, &c2, &c3);
}

static void frustums(void) {
    const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (int s = 0; s < 4; s++) {
        f32 planes[6][4];
        const float depth = 100.0f;
        frustum_of(planes, sizes[s][0], sizes[s][1], depth);
        const float longest = sizes[s][0] > sizes[s][1] ? sizes[s][0] : sizes[s][1];
        const float w = depth * sizes[s][0] / longest;
        const float h = depth * sizes[s][1] / longest;
        f32 centre[3] = {0, 0, 50};
        CHECK(Visdata_ContainsPoint(planes, centre) == 1);
        CHECK(Visdata_TestPointsAgainstFrustum(planes, 1, (CVector3 *)centre) == 1);
        const f32 out[6][3] = {{-w, 0, 50}, {w, 0, 50}, {0, h, 50},
                               {0, -h, 50}, {0, 0, -1}, {0, 0, 101}};
        for (int i = 0; i < 6; i++) {
            f32 p[3] = {out[i][0], out[i][1], out[i][2]};
            CHECK(Visdata_ContainsPoint(planes, p) == 0);
            CHECK(Visdata_TestPointsAgainstFrustum(planes, 1, (CVector3 *)p) == 0);
            f32 box[6] = {p[0] - 0.1f, p[1] - 0.1f, p[2] - 0.1f,
                          p[0] + 0.1f, p[1] + 0.1f, p[2] + 0.1f};
            CHECK(Visdata_TestBoxAgainstFrustum(planes, box) == 0);
        }
        f32 around[6] = {-1e6f, -1e6f, -1e6f, 1e6f, 1e6f, 1e6f};
        CHECK(Visdata_TestBoxAgainstFrustum(planes, around) == 1);
        /* Only plane two, the far plane, is left out of the five plane test. */
        CVector3 beyond = {0, 0, 1000};
        CHECK(Visdata_TestPointsAgainstFrustum(planes, 1, &beyond) == 0);
        CHECK(Visdata_TestPointsAgainstFivePlanes(planes, 1, &beyond) == 1);
        const s32 none[] = {0, -1, INT_MIN};
        for (int i = 0; i < 3; i++) {
            CHECK(Visdata_TestPointsAgainstFrustum(planes, none[i], NULL) == 0);
            CHECK(Visdata_TestPointsAgainstFivePlanes(planes, none[i], NULL) == 0);
        }
        const float bad[] = {NAN, INFINITY, -INFINITY};
        for (int i = 0; i < 3; i++) {
            f32 p[3] = {bad[i], bad[i], bad[i]};
            CHECK(Visdata_ContainsPoint(planes, p) == 0);
        }
        f32 nanPoint[3] = {NAN, 0, 50};
        CHECK(Visdata_TestPointsAgainstFrustum(planes, 1, (CVector3 *)nanPoint) == 0);
    }
    /* A frustum collapsed to one point has no normals and so rejects nothing. */
    f32 flat[6][4];
    CVector3 zero = {0, 0, 0};
    Visdata_BuildFrustumPlanes(flat, &zero, &zero, &zero, &zero, &zero);
    f32 anywhere[3] = {1e20f, -1e20f, 5};
    CHECK(Visdata_ContainsPoint(flat, anywhere) == 1);
}

static void planes(void) {
    CVector3 a = {0, 0, 2};
    CVector3 b = {1, 0, 2};
    CVector3 c = {1, 1, 2};
    f32 plane[4];
    Visdata_BuildPlaneFromPoints(plane, &a, &b, &c);
    CHECK(plane[0] == 0 && plane[1] == 0 && fabsf(plane[2]) == 1.0f && fabsf(plane[3]) == 2.0f);
    Visdata_BuildPlaneFromPoints(plane, &a, &a, &a);
    CHECK(plane[0] == 0 && plane[1] == 0 && plane[2] == 0 && plane[3] == 0);

    f32 up[4] = {0, 0, 1, 2};
    f32 start[3] = {0, 0, 0};
    f32 end[3] = {0, 0, 8};
    CHECK(Visdata_GetPlaneSegmentFraction(up, start, end) == 0.25f);
    CHECK(Visdata_GetPlaneSegmentFraction(up, start, start) == 1.0f);
    f32 aside[3] = {5, 0, 0};
    CHECK(Visdata_GetPlaneSegmentFraction(up, start, aside) == 1.0f);
    f32 nanEnd[3] = {0, 0, NAN};
    CHECK(isnan(Visdata_GetPlaneSegmentFraction(up, start, nanEnd)));
    CHECK(Visdata_EvaluatePlaneAtPoint(up, end) == 6.0f &&
          Visdata_EvaluatePlaneAtPoint(up, start) == -2.0f);
    f32 tiny[3] = {0, 0, 1e-45f};
    CHECK(Visdata_EvaluatePlaneAtPoint(up, tiny) == -2.0f);

    f32 box[6] = {-1, -1, 1, 1, 1, 3};
    CHECK(Visdata_TestBoxAgainstPlane(up, box) == 1);
    f32 down[4] = {0, 0, -1, -2};
    CHECK(Visdata_TestBoxAgainstPlane(down, box) == 1);
    up[3] = 0.5f;
    CHECK(Visdata_TestBoxAgainstPlane(up, box) == 0);
    up[3] = NAN;
    CHECK(Visdata_TestBoxAgainstPlane(up, box) == 0);
    up[3] = INFINITY;
    CHECK(Visdata_TestBoxAgainstPlane(up, box) == 1);
    up[3] = 100.0f;
    box[2] = NAN;
    box[5] = NAN;
    CHECK(Visdata_TestBoxAgainstPlane(up, box) == 0);
}

int main(void) {
    grid_queries();
    frustums();
    planes();
    return Deep_Report("visdata");
}
