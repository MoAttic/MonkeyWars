/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Region bounds, colours and polygons, and the visibility grid and frustum tests, on degenerate
 * inputs. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/PACKED.H"
#include "COMMON/SCENERECAT10C0.H"
#include "GREGION/GREGION.H"
#include "test_check.h"

extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);

extern void Region_ComputePointBounds(f32 *bounds, s32 count, CVector3 *points);
extern void Gregion_ExpandHorizontalBounds(f32 *bounds, s32 count, CVector3 *points);
extern void Gregion_ShiftColorHue(u8 hue, u8 r, u8 g, u8 b, void *outR, void *outG, void *outB);
extern void Gregion_DesaturateColor(u8 amount, u8 r, u8 g, u8 b, u8 *outR, u8 *outG, u8 *outB);
extern void Gregion_DarkenColor(u8 percent, u8 r, u8 g, u8 b, u8 *outR, u8 *outG, u8 *outB);
extern s32 Visdata_GetVisibilityCellState(ResourceBitGrid *grid, s32 x, s32 y);
extern int Visdata_TestVisibilityGridBit(ResourceBitGrid *grid, int x, int y, int z);
extern void Visdata_SelectVisibilityCell(ResourceBitGrid *grid, s32 x, s32 y);
extern s32 Visdata_ReadNextVisibilityBit(ResourceBitGrid *grid);
extern void Visdata_BuildFrustumPlanes(void *planes, CVector3 *eye, CVector3 *c0, CVector3 *c1,
                                       CVector3 *c2, CVector3 *c3);
extern void Visdata_BuildPlaneFromPoints(void *plane, void *a, void *b, void *c);
extern f32 Visdata_GetPlaneSegmentFraction(f32 *plane, f32 *start, f32 *end);
extern f32 Visdata_EvaluatePlaneAtPoint(f32 *plane, f32 *point);
extern s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);
extern s32 Visdata_TestPointsAgainstFrustum(void *planes, s32 count, CVector3 *points);
extern s32 Visdata_TestPointsAgainstFivePlanes(void *frustum, s32 count, CVector3 *points);
extern s32 Visdata_TestBoxAgainstFrustum(f32 (*planes)[4], f32 *box);
extern s32 Visdata_TestBoxAgainstPlane(f32 *plane, f32 *box);

static void test_bounds(void) {
    CVector3 points[4] = {{1.0f, 1.0f, 1.0f},
                          {1337.0f, -777.0f, 419.0f},
                          {NAN, NAN, NAN},
                          {-20000.0f, 1999.0f, 10984.0f}};
    f32 box[6] = {9.0f, 9.0f, 9.0f, 9.0f, 9.0f, 9.0f};

    Region_ExpandPointBounds(box, 0, points);
    Region_ExpandPointBounds(box, -1, points);
    Region_ExpandPointBounds(box, INT_MIN, NULL);
    Region_ComputePointBounds(box, 0, NULL);
    Region_ComputeHorizontalBounds(box, 0, NULL);
    Gregion_ExpandHorizontalBounds(box, 0, NULL);
    for (int i = 0; i < 6; i++) {
        Test_Check(box[i] == 9.0f, "no points leave the bounds");
    }

    Region_ComputePointBounds(box, 1, points);
    Test_Check(box[0] == 1.0f && box[5] == 1.0f, "one point is its own box");
    Region_ComputePointBounds(box, 4, points);
    Test_Check(box[3] >= box[0] && box[4] >= box[1] && box[5] >= box[2],
               "a NaN point keeps the box ordered");
    Test_Check(box[0] == -20000.0f && box[5] == 10984.0f, "the points after a NaN still count");

    f32 flat[4];
    Region_ComputeHorizontalBounds(flat, 2, points);
    Test_Check(flat[0] == 1.0f && flat[1] == 1.0f && flat[2] == 1337.0f && flat[3] == 419.0f,
               "horizontal box");

    CVector3 far[2] = {{INFINITY, 0.0f, -INFINITY}, {FLT_TRUE_MIN, 0.0f, -FLT_TRUE_MIN}};
    Region_ComputeHorizontalBounds(flat, 2, far);
    Test_Check(flat[0] == FLT_TRUE_MIN && flat[2] == INFINITY && flat[1] == -INFINITY,
               "infinite horizontal box");
}

static void test_colours(void) {
    const u8 samples[][3] = {{0, 0, 0}, {255, 255, 255}, {255, 0, 0}, {1, 2, 3}, {37, 184, 90}};
    for (size_t s = 0; s < 5; s++) {
        const u8 r = samples[s][0], g = samples[s][1], b = samples[s][2];
        const u8 top = r > g ? (r > b ? r : b) : (g > b ? g : b);
        u8 out[3];
        for (int hue = 0; hue < 256; hue++) {
            Gregion_ShiftColorHue((u8)hue, r, g, b, &out[0], &out[1], &out[2]);
            Test_Check(out[0] <= top && out[1] <= top && out[2] <= top,
                       "a hue shift never brightens");
        }
        Gregion_ShiftColorHue(0, r, g, b, &out[0], &out[1], &out[2]);
        Test_Check(out[0] == r && out[1] == g && out[2] == b, "hue 0 copies");
        for (int amount = 0; amount <= 100; amount++) {
            Gregion_DesaturateColor((u8)amount, r, g, b, &out[0], &out[1], &out[2]);
            Test_Check(out[0] <= top && out[1] <= top && out[2] <= top,
                       "desaturation stays under the peak");
            Gregion_DarkenColor((u8)amount, r, g, b, &out[0], &out[1], &out[2]);
            Test_Check(out[0] <= r && out[1] <= g && out[2] <= b, "darkening never brightens");
        }
        Test_Check(out[0] == 0 && out[1] == 0 && out[2] == 0, "fully darkened is black");
    }
}

static void test_polygons(void) {
    CVector3 spot = {5.0f, 7.0f, 5.0f};
    Node75 point = {.prev = &spot, .cur = &spot, .next = &spot};
    CVector3 wall[3] = {{0.0f, 0.0f, 0.0f}, {0.0f, 10.0f, 0.0f}, {10.0f, 20.0f, 0.0f}};
    Node75 upright = {.prev = &wall[0], .cur = &wall[1], .next = &wall[2]};
    CVector3 out;
    CQuatern turn;

    Test_Check(Region_IsPointInTriangleXZ(NULL, NAN, NAN) == 1, "no triangle holds everything");
    Test_Check(Region_GetPolygonHeight(NULL, 0.0f, 0.0f) == -14336.0f,
               "no polygon has the missing height");
    Test_Check(Region_GetPolygonHeight(&upright, 3.0f, 3.0f) ==
                   (0.0f + 10.0f + 20.0f) * 0.33333334f,
               "a vertical polygon has its mean height");
    for (s32 edge = -1; edge <= 3; edge++) {
        Test_Check(Region_GetTriangleEdgeAngle(&point, edge) == 0.0f,
                   "a zero length edge has no angle");
    }
    Region_GetNodeEdgeCross(&out, &point);
    Test_Check(out.x == 0.0f && out.y == 0.0f && out.z == 0.0f, "a point polygon has no area");
    Region_GetPolygonUpQuat(&turn, &point);
    Test_Check(isfinite(turn.w), "a point polygon gives a finite turn");
    Region_GetNodeEdgeCross(&out, NULL);
    Test_Check(out.x == 0.0f && out.y == 1.0f && out.z == 0.0f, "no polygon crosses straight up");
    Region_GetCachedCeilingNormal(&out, NULL);
    Test_Check(out.x == 0.0f && out.y == -1.0f && out.z == 0.0f, "no ceiling points straight down");

    s32 packedWords[4] = {INT_MIN, -1, 0, INT_MAX};
    Region_ScaleWordsToFloats(packedWords);
    f32 scaled[4];
    memcpy(scaled, packedWords, sizeof scaled);
    Test_Check(isfinite(scaled[0]) && scaled[0] < 0.0f && scaled[2] == 0.0f && scaled[3] > 0.0f,
               "scaled words");

    static CGameRegion table[2];
    CGameRegion region;
    Packed source = {0};
    static char base[64];
    source.second[0] = 0xFFFF;
    source.second[1] = 1;
    source.second[2] = 0;
    source.first[1] = 2;
    Region_DecodePackedRegion(&region, &source, base, 0, (char *)table);
    Test_Check(region.second[0] == NULL, "0xFFFF is no neighbour");
    Test_Check((void *)region.second[1] == (void *)&table[1] &&
                   (void *)region.second[2] == (void *)&table[0],
               "neighbours");
    Test_Check((char *)region.first[1] == base + 32, "vertex offset");
}

/* Neighbouring polygons point at each other, so the group walks have to stop on a ring. */
static void test_group_ring(void) {
    CVector3 v[3] = {{0.0f, 1.0f, 0.0f}, {1.0f, 2.0f, 0.0f}, {0.0f, 3.0f, 1.0f}};
    struct ModelTreeNode a = {.modelId = 7, .flags = 2, .vertices = {&v[0], &v[1], &v[2]}};
    struct ModelTreeNode b = a;
    a.branches[0] = a.branches[1] = &b;
    b.branches[0] = &a;
    b.branches[2] = &b;

    Region_SetNodeGroupFlag(NULL);
    Region_ClearNodeGroupFlag(NULL);
    Region_SetNodeGroupFlag(&a);
    Test_Check(a.flags == 6 && b.flags == 6, "the ring is marked once");
    Region_ClearNodeGroupFlag(&a);
    Test_Check(a.flags == 2 && b.flags == 2, "the ring is cleared");
    const float heights[] = {1337.0f, -FLT_MAX, INFINITY, FLT_TRUE_MIN};
    for (size_t h = 0; h < 4; h++) {
        Region_SetMatchingVertexHeights(&a, heights[h], 7);
        Test_Check(v[0].y == heights[h] && v[1].y == heights[h] && v[2].y == heights[h],
                   "ring height");
    }
    Region_SetMatchingVertexHeights(&a, 0.0f, 8);
    Test_Check(v[0].y == FLT_TRUE_MIN, "another group is left alone");
}

static void test_visibility_grid(void) {
    static ResourceBitGrid grid;
    static uint8_t bytes[128];
    memset(bytes, 0xFF, sizeof bytes);
    grid.reader.data = bytes;
    grid.originX = 20000;
    grid.originY = 10984;
    const s16 codes[] = {-3, -2, -1, 0};
    const s32 states[] = {0, 1, 3, 2};
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i < 17 * 17; i++) {
            grid.cells[i] = codes[c];
        }
        for (s32 dx = -9; dx <= 9; dx++) {
            for (s32 dy = -9; dy <= 9; dy++) {
                const bool inside = dx > -9 && dx < 9 && dy > -9 && dy < 9;
                const s32 got =
                    Visdata_GetVisibilityCellState(&grid, grid.originX + dx, grid.originY + dy);
                Test_Check(got == (inside ? states[c] : 0), "cell state by reach");
                grid.cellState = -7;
                Visdata_SelectVisibilityCell(&grid, grid.originX + dx, grid.originY + dy);
                Test_Check(grid.cellState == (inside ? states[c] : -7), "selection by reach");
            }
        }
        Test_Check(Visdata_GetVisibilityCellState(&grid, 0, 0) == 0, "a far cell is nothing");
        Test_Check(Visdata_TestVisibilityGridBit(&grid, 0, 0, 0) == 0, "a far cell hides");
    }
    grid.cellState = 1;
    Test_Check(Visdata_ReadNextVisibilityBit(&grid) == 1, "a whole cell is visible");
    grid.cellState = 3;
    Test_Check(Visdata_ReadNextVisibilityBit(&grid) == 0, "state 3 reads no bit");
    grid.cellState = 2;
    grid.reader.bitPos = 5;
    Test_Check(Visdata_ReadNextVisibilityBit(&grid) == 1 && grid.reader.bitPos == 6,
               "a coded cell reads a bit");
}

typedef struct {
    uint8_t *bytes;
    uint32_t at;
} Writer;

static void put(Writer *w, uint32_t value, uint32_t width) {
    for (uint32_t i = 0; i < width; i++, w->at++) {
        const uint32_t bit = ((value >> i) & 1u) << (w->at & 7u);
        w->bytes[w->at / 8u] = (uint8_t)((uint32_t)w->bytes[w->at / 8u] | bit);
    }
}

/* One default stream and one bounded stream, each a header of six floats and 289 two bit cells. */
static void test_region_grid_decode(void) {
    static struct {
        u32 count;
        u32 offsets[3];
        uint8_t stream[2][512];
    } source;
    source.count = 2;
    source.offsets[0] = offsetof(__typeof__(source), stream[0]);
    source.offsets[1] = offsetof(__typeof__(source), stream[1]);
    source.offsets[2] = sizeof source;
    const float bounds[6] = {1.0f, 1.0f, 1.0f, 419.0f, 777.0f, 1999.0f};
    Writer fallback = {source.stream[0], 0};
    for (int i = 0; i < 289; i++) {
        put(&fallback, 1, 2);
    }
    Writer bounded = {source.stream[1], 0};
    for (int i = 0; i < 6; i++) {
        u32 bits;
        memcpy(&bits, &bounds[i], 4);
        put(&bounded, bits, 31); /* the sign bit is clear in every bound */
        put(&bounded, 0, 1);
    }
    for (int i = 0; i < 289; i++) {
        put(&bounded, i == 0 ? 2 : i == 1 ? 3 : 0, 2);
    }
    put(&bounded, 9, 9);

    static ResourceBitGrid grid;
    CVector3 inside = {37.0f, 37.0f, 37.0f};
    Visdata_DecodeRegionGrid(&grid, -1337, 777, (DraftStreamData *)&source, &inside);
    Test_Check(grid.originX == -1337 && grid.originY == 777, "origin");
    Test_Check(grid.cells[0] == 192 + 578, "a coded cell holds its stream offset");
    Test_Check(grid.cells[1] == 3 && grid.cells[2] == -3 && grid.cells[288] == -3, "plain cells");

    const CVector3 outside[] = {{1.0f, 37.0f, 37.0f}, {NAN, NAN, NAN}, {INFINITY, 37.0f, 37.0f}};
    for (int i = 0; i < 3; i++) {
        CVector3 position = outside[i];
        Visdata_DecodeRegionGrid(&grid, 0, 0, (DraftStreamData *)&source, &position);
        Test_Check(grid.cells[0] == -2 && grid.cells[288] == -2,
                   "outside every box takes the default stream");
    }
}

static void test_planes(void) {
    f32 planes[6][4] = {{1, 0, 0, 1337}, {-1, 0, 0, 0},  {0, 1, 0, 777},
                        {0, -1, 0, 0},   {0, 0, 1, 419}, {0, 0, -1, 0}};
    f32 inside[3] = {1.0f, 1.0f, 1.0f};
    f32 edge[3] = {1337.0f, 777.0f, 419.0f};
    f32 nowhere[3] = {NAN, 1.0f, 1.0f};
    f32 box[6] = {1.0f, 1.0f, 1.0f, 2.0f, 2.0f, 2.0f};
    f32 beyond[6] = {20000.0f, 10984.0f, 1999.0f, 20001.0f, 10985.0f, 2000.0f};

    Test_Check(Visdata_ContainsPoint(planes, inside) && Visdata_ContainsPoint(planes, edge),
               "inside and on");
    Test_Check(!Visdata_ContainsPoint(planes, nowhere), "a NaN point is not contained");
    Test_Check(Visdata_TestBoxAgainstFrustum(planes, box) &&
                   !Visdata_TestBoxAgainstFrustum(planes, beyond),
               "boxes");
    Test_Check(Visdata_TestBoxAgainstPlane(planes[0], box) &&
                   !Visdata_TestBoxAgainstPlane(planes[0], beyond),
               "plane");
    Test_Check(!Visdata_TestPointsAgainstFrustum(planes, 0, NULL), "no points are never visible");
    Test_Check(!Visdata_TestPointsAgainstFrustum(planes, -1, NULL),
               "a negative count is no points");
    Test_Check(!Visdata_TestPointsAgainstFivePlanes(planes, 0, NULL),
               "no points against five planes");
    Test_Check(Visdata_TestPointsAgainstFivePlanes(planes, 1, (CVector3 *)inside),
               "one point against five planes");

    f32 along[3] = {0.0f, 5.0f, 0.0f};
    f32 origin[3] = {0.0f, 0.0f, 0.0f};
    Test_Check(Visdata_GetPlaneSegmentFraction(planes[0], origin, along) == 1.0f,
               "a parallel segment");
    Test_Check(Visdata_GetPlaneSegmentFraction(planes[0], origin, edge) == 1.0f,
               "a segment ending on the plane");
    Test_Check(Visdata_EvaluatePlaneAtPoint(planes[0], edge) == 0.0f, "on the plane");

    CVector3 one = {1.0f, 1.0f, 1.0f};
    f32 flat[4];
    Visdata_BuildPlaneFromPoints(flat, &one, &one, &one);
    f32 frustum[6][4];
    Visdata_BuildFrustumPlanes(frustum, &one, &one, &one, &one, &one);
    for (int i = 0; i < 6; i++) {
        Test_Check(!isinf(frustum[i][0]) && !isinf(frustum[i][3]),
                   "a collapsed frustum has no infinite plane");
    }
}

int main(void) {
    test_bounds();
    test_colours();
    test_polygons();
    test_group_ring();
    test_visibility_grid();
    test_region_grid_decode();
    test_planes();
    return 0;
}
