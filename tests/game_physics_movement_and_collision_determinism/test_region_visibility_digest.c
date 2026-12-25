/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Region bounds, surface normals and visibility cells. The region caches are keyed by polygon
 * address, so each run empties them the way a scene load does. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MODEL_TREE_REGION_OPERATIONS.H"
#include "COMMON/OBJB.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/PACKED.H"
#include "GREGION/GREGION.H"
#include "SYSTEM/VISDATA.H"
#include "digest.h"

extern float g_frameElapsedTime;
extern Node75 *g_regionCachedEdgePolygon;
extern Node75 *g_regionCachedNormalPolygon;
extern void *g_cachedCeilingCrossProductNode;
extern void *g_cachedSurfaceNormalNode;
extern CVector3 *Region_GetCachedCeilingNormal(CVector3 *out, Node75 *node);

extern s32 Region_IsPointInTriangleXZ(Node75 *triangle, f32 x, f32 z);
extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
extern CVector3 *Region_GetNodeNormal(CVector3 *out, Node75 *node);
extern CVector3 *Region_GetNodeEdgeCross(CVector3 *out, Node75 *node);
extern f32 Region_GetTriangleEdgeAngle(void *triangle, s32 edgeIndex);
extern s32 Region_TestPolygonSlopeFlag(Node75 *polygon);
extern void Region_ComputePointBounds(f32 *pointBounds, s32 pointCount, CVector3 *pointCursor);
extern void Region_ExpandPointBounds(f32 *bounds, s32 pointCount, CVector3 *points);
extern void Region_ComputeHorizontalBounds(void *bounds, s32 pointCount, void *points);
extern f32 Region_SetNodeGroupHeight(struct ModelTreeNode *node, f32 height);
extern void Region_SetNodeGroupFlag(void *node);
extern void AnimPool_InitializeBitReader(BitReader *reader, void *data);
extern void Visdata_BuildFrustumPlanes(PlaneEquation *planes, CVector3 *eye, CVector3 *c0,
                                       CVector3 *c1, CVector3 *c2, CVector3 *c3);
extern f32 Visdata_GetPlaneSegmentFraction(f32 *plane, f32 *segmentStart, f32 *segmentEnd);
extern f32 Visdata_EvaluatePlaneAtPoint(f32 *plane, f32 *point);
extern s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);
extern s32 Visdata_TestPointsAgainstFrustum(CQuatern *planes, s32 count, CVector3 *points);
extern s32 Visdata_TestPointsAgainstFivePlanes(struct Frustum *frustum, s32 count,
                                               CVector3 *points);
extern s32 Visdata_TestBoxAgainstFrustum(f32 (*planes)[4], f32 *boxBounds);
extern s32 Visdata_TestBoxAgainstPlane(f32 *plane, f32 *boxBounds);
extern s32 Visdata_GetVisibilityCellState(ResourceBitGrid *grid, s32 cellX, s32 cellY);
extern int Visdata_TestVisibilityGridBit(ResourceBitGrid *grid, int x, int y, int z);
extern void Visdata_SelectVisibilityCell(ResourceBitGrid *grid, s32 x, s32 y);
extern s32 Visdata_ReadNextVisibilityBit(ResourceBitGrid *grid);

enum { NODES = 5, STEPS = 8 };

static void empty_region_caches(void) {
    g_regionCachedEdgePolygon = NULL;
    g_regionCachedNormalPolygon = NULL;
    g_cachedCeilingCrossProductNode = NULL;
    g_cachedSurfaceNormalNode = NULL;
}

/* Triangles that share no vertex, from level to steep, the last one vertical. A vertex of the level
 * carries its floor height and its ceiling height. */
static void build_terrain(const Case *at, CollisionBuildVertex (*corners)[3], Node75 *nodes) {
    for (int i = 0; i < NODES; i++) {
        const float rise = (i == NODES - 1) ? 0.0f : at->width * 0.3f * (float)i;
        const float roof = at->width + (float)i;

        corners[i][0] = (CollisionBuildVertex){0.0f, (float)i, 0.0f, roof};
        corners[i][1] = (CollisionBuildVertex){0.0f, (float)i, at->depth, roof + 1.0f};
        corners[i][2] = (CollisionBuildVertex){at->width, (float)i + rise, 0.0f, roof + rise};
        if (i == NODES - 1) {
            corners[i][2] = (CollisionBuildVertex){0.0f, at->width, at->depth * 0.5f, roof};
        }
        memset(&nodes[i], 0, sizeof nodes[i]);
        nodes[i].flags = (i % 2 != 0) ? 0x2000 : 0x2008;
        nodes[i].prev = &corners[i][0];
        nodes[i].cur = &corners[i][1];
        nodes[i].next = &corners[i][2];
    }
}

static void surface_scenario(Digest *digest, const Case *at) {
    static CollisionBuildVertex corners[NODES][3];
    static Node75 nodes[NODES];

    empty_region_caches();
    build_terrain(at, corners, nodes);
    for (int i = 0; i < NODES * 2; i++) {
        /* Alternates between polygons, so the cached normal is both reused and replaced. */
        Node75 *node = &nodes[(i * 2) % NODES];
        CVector3 normal;
        CQuatern turn;

        Region_GetNodeNormal(&normal, node);
        digest_floats(digest, &normal, 3);
        Region_GetNodeEdgeCross(&normal, node);
        digest_floats(digest, &normal, 3);
        Region_GetPolygonUpQuat(&turn, node);
        digest_floats(digest, &turn, 4);
        Region_GetCachedUpQuat(&turn, node);
        digest_floats(digest, &turn, 4);
        Region_GetCachedCeilingNormal(&normal, node);
        digest_floats(digest, &normal, 3);
        digest_int(digest, Region_TestPolygonSlopeFlag(node));
        for (int edge = 0; edge < 3; edge++) {
            digest_float(digest, Region_GetTriangleEdgeAngle(node, edge));
        }
        for (int x = 0; x < STEPS; x++) {
            for (int z = 0; z < STEPS; z++) {
                const float px = at->width * ((float)x - 1.0f) / 5.0f;
                const float pz = at->depth * ((float)z - 1.0f) / 5.0f;

                digest_int(digest, Region_IsPointInTriangleXZ(node, px, pz));
                digest_float(digest, Region_GetPolygonHeight(node, px, pz));
            }
        }
    }
}

static void bounds_scenario(Digest *digest, const Case *at) {
    CVector3 points[STEPS * STEPS];
    f32 bounds[6];
    f32 expanded[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    f32 flat[4];

    for (int i = 0; i < STEPS * STEPS; i++) {
        points[i].x = at->width * (float)((i * 13) % 31) / 30.0f - at->width * 0.5f;
        points[i].y = at->width * (float)((i * 7) % 29) / 28.0f;
        points[i].z = at->depth * (float)((i * 11) % 23) / 22.0f - at->depth * 0.25f;
    }
    Region_ComputePointBounds(bounds, STEPS * STEPS, points);
    digest_floats(digest, bounds, 6);
    Region_ExpandPointBounds(expanded, STEPS * STEPS, points);
    digest_floats(digest, expanded, 6);
    Region_ComputeHorizontalBounds(flat, STEPS * STEPS, points);
    digest_floats(digest, flat, 4);
}

/* A ring of triangles of one group, walked from its first member. */
static void group_scenario(Digest *digest, const Case *at) {
    static CVector3 corners[NODES][3];
    static struct ModelTreeNode tree[NODES];

    for (int i = 0; i < NODES; i++) {
        memset(&tree[i], 0, sizeof tree[i]);
        tree[i].modelId = 7;
        tree[i].flags = 2;
        for (int k = 0; k < 3; k++) {
            corners[i][k] = (CVector3){at->width * (float)i, (float)k, at->depth * (float)k};
            tree[i].vertices[k] = &corners[i][k];
        }
        tree[i].branches[0] = &tree[(i + 1) % NODES];
    }
    Region_SetNodeGroupFlag(&tree[0]);
    digest_float(digest, Region_SetNodeGroupHeight(&tree[0], at->width / 3.0f));
    for (int i = 0; i < NODES; i++) {
        digest_int(digest, tree[i].flags);
        digest_floats(digest, corners[i], 9);
    }
}

static void frustum_scenario(Digest *digest, const Case *at) {
    CVector3 eye = {0.0f, 0.0f, 0.0f};
    CVector3 c0 = {-at->width, at->depth, at->width};
    CVector3 c1 = {at->width, at->depth, at->width};
    CVector3 c2 = {-at->width, -at->depth, at->width};
    CVector3 c3 = {at->width, -at->depth, at->width};
    PlaneEquation planes[6];
    f32 packed[6][4];

    Visdata_BuildFrustumPlanes(planes, &eye, &c0, &c1, &c2, &c3);
    _Static_assert(sizeof planes == sizeof packed, "a plane is four floats");
    memcpy(packed, planes, sizeof packed);
    digest_floats(digest, packed, 24);
    for (int x = 0; x < STEPS; x++) {
        for (int z = 0; z < STEPS; z++) {
            f32 point[3] = {at->width * ((float)x - 3.5f) / 3.0f,
                            at->depth * ((float)z - 3.5f) / 5.0f,
                            at->width * (float)(x + z) / 12.0f};
            f32 box[6] = {point[0],
                          point[1],
                          point[2],
                          point[0] + at->width * 0.1f,
                          point[1] + at->depth * 0.1f,
                          point[2] + 1.0f};
            CVector3 corner[2] = {{box[0], box[1], box[2]}, {box[3], box[4], box[5]}};

            digest_int(digest, Visdata_ContainsPoint(packed, point));
            digest_int(digest, Visdata_TestBoxAgainstFrustum(packed, box));
            digest_int(digest, Visdata_TestPointsAgainstFrustum((CQuatern *)planes, 2, corner));
            digest_int(digest,
                       Visdata_TestPointsAgainstFivePlanes((struct Frustum *)packed, 2, corner));
            for (int plane = 0; plane < 6; plane++) {
                digest_int(digest, Visdata_TestBoxAgainstPlane(packed[plane], box));
                digest_float(digest, Visdata_EvaluatePlaneAtPoint(packed[plane], point));
                digest_float(digest,
                             Visdata_GetPlaneSegmentFraction(packed[plane], &box[0], &box[3]));
            }
        }
    }
}

static void cell_scenario(Digest *digest, const Case *at) {
    static _Alignas(8) u8 stream[16384]; /* past the last bit of the highest cell below */
    static ResourceBitGrid grid;
    const int originX = (int)(at->width / 64.0f);
    const int originZ = (int)(at->depth / 64.0f);

    for (size_t i = 0; i < sizeof stream; i++) {
        stream[i] = (u8)(i * 37u + (unsigned)at->width);
    }
    memset(&grid, 0, sizeof grid);
    AnimPool_InitializeBitReader(&grid.reader, stream);
    grid.originX = originX;
    grid.originY = originZ;
    for (int i = 0; i < 17 * 17; i++) {
        grid.cells[i] = (i % 5 == 4) ? (s16)(i * 11) : (s16)(-(i % 5));
    }
    for (int x = originX - 10; x <= originX + 10; x++) {
        for (int y = originZ - 10; y <= originZ + 10; y++) {
            digest_int(digest, Visdata_GetVisibilityCellState(&grid, x, y));
            digest_int(digest,
                       Visdata_TestVisibilityGridBit(&grid, x, y, (int)((unsigned)(x + y) % 8u)));
            Visdata_SelectVisibilityCell(&grid, x, y);
            digest_int(digest, grid.cellState);
            for (int bit = 0; bit < 4; bit++) {
                digest_int(digest, Visdata_ReadNextVisibilityBit(&grid));
            }
        }
    }
}

int main(void) {
    check_scenario("surface", surface_scenario, 4);
    check_scenario("bounds", bounds_scenario, 4);
    check_scenario("group", group_scenario, 4);
    check_scenario("frustum", frustum_scenario, 4);
    check_scenario("cell", cell_scenario, 3);
    return 0;
}
