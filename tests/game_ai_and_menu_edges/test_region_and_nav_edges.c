/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the collision region and bot route helpers: missing and degenerate polygons, empty and single node
 * graphs, full goal lists, extreme finite coordinates and the boundary colours of the region tint. */
#include "AI/NAV/SEARCH_NODE_STATE.H"
#include "AI/ROUTE_RELATION_GRID.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PACKED.H"
#include "GREGION/GREGION.H"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern CVector3 *Region_GetNodeNormal(CVector3 *out, Node75 *node);
extern s32 Region_TestPolygonSlopeFlag(Node75 *polygon);
extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
extern f32 Region_SetNodeGroupHeight(struct ModelTreeNode *node, f32 height);
extern void Region_ComputePointBounds(f32 *bounds, s32 count, CVector3 *points);
extern void Gregion_ExpandHorizontalBounds(f32 *bounds, s32 count, CVector3 *points);
extern void Gregion_ShiftColorHue(u8 hue, u8 red, u8 green, u8 blue, void *red_out, void *green_out, void *blue_out);
extern void Gregion_DarkenColor(unsigned char percent, unsigned char red, unsigned char green, unsigned char blue,
                                unsigned char *red_out, unsigned char *green_out, unsigned char *blue_out);
extern void Route_ClearGoalList(void *graph);
extern void Route_SearchPathByKey(void *graph, s32 key);
extern void Route_SearchSingleGoalPath(void *graph, s32 start, s32 goal);
extern void Route_ReconstructSearchPath(void *graph, s32 *output, s32 count);
extern void Nav_AddGoalNode(CNavData *graph, int id);
extern s32 Nav_HasOpenSearchNodes(CNavData *graph);
extern s32 Nav_IsPickupObjectInPairCategory(s32 object);
extern s32 Nav_IsPickupObjectInSixEntryCategory(s32 object);

enum { GOALS = 64, NODES = 3, WALL_FLAG = 8, SLOPE_FLAG = 0x2000, GROUP_FLAG = 2, MARKED_GROUP_FLAGS = 6 };

/* A level triangle, a triangle standing upright and one with no area. */
static CVector3 flat_corners[3] = {{0.0f, 5.0f, 0.0f}, {0.0f, 5.0f, 10.0f}, {10.0f, 5.0f, 0.0f}};
static CVector3 wall_corners[3] = {{0.0f, 0.0f, 0.0f}, {0.0f, 30.0f, 0.0f}, {10.0f, 0.0f, 0.0f}};
static CVector3 point_corners[3] = {{2.0f, 9.0f, 2.0f}, {2.0f, 9.0f, 2.0f}, {2.0f, 9.0f, 2.0f}};
static Node75 flat = {.flags = SLOPE_FLAG, .prev = &flat_corners[0], .cur = &flat_corners[1], .next = &flat_corners[2]};
static Node75 wall = {.flags = SLOPE_FLAG, .prev = &wall_corners[0], .cur = &wall_corners[1], .next = &wall_corners[2]};
static Node75 speck = {.prev = &point_corners[0], .cur = &point_corners[1], .next = &point_corners[2]};
static Node75 marked_wall = {.flags = WALL_FLAG};

static bool near_value(f32 value, f32 expected) {
    return fabsf(value - expected) < 0.01f;
}

static void test_polygons(void) {
    CVector3 normal;
    CQuatern turn;

    Test_Check(Region_IsPointInTriangleXZ(nullptr, FLT_MAX, -FLT_MAX) == 1, "no polygon holds every point");
    Test_Check(Region_IsPointInTriangleXZ(&flat, 1.0f, 1.0f) == 1, "an inner point is inside");
    Test_Check(Region_IsPointInTriangleXZ(&flat, 0.0f, 0.0f) == 1, "a corner is inside");
    Test_Check(Region_IsPointInTriangleXZ(&flat, 5.0f, 5.0f) == 1, "the long edge is inside");
    Test_Check(Region_IsPointInTriangleXZ(&flat, -0.001f, 1.0f) == 0, "a point past an edge is outside");
    Test_Check(Region_IsPointInTriangleXZ(&flat, FLT_MAX, 1.0f) == 0, "the farthest point is outside");

    Test_Check(Region_GetPolygonHeight(nullptr, 0.0f, 0.0f) == -14336.0f, "no polygon gives the missing height");
    Test_Check(Region_GetPolygonHeight(&flat, 3.0f, 3.0f) == 5.0f, "a level floor has one height");
    Test_Check(near_value(Region_GetPolygonHeight(&flat, 1.0e6f, -1.0e6f), 5.0f), "its plane goes on past the edges");
    Test_Check(near_value(Region_GetPolygonHeight(&wall, 3.0f, 3.0f), 10.0f), "an upright polygon gives the mean");
    Test_Check(near_value(Region_GetPolygonHeight(&speck, 100.0f, 100.0f), 9.0f), "a polygon with no area too");

    Test_Check(Region_TestPolygonSlopeFlag(nullptr) == 0, "no polygon is no wall");
    Test_Check(Region_TestPolygonSlopeFlag(&marked_wall) == WALL_FLAG, "an unsloped polygon answers its wall flag");
    Test_Check(Region_TestPolygonSlopeFlag(&flat) == 0, "a level polygon is no wall");
    Test_Check(Region_TestPolygonSlopeFlag(&wall) == 1, "an upright polygon is a wall");

    Region_GetPolygonUpQuat(&turn, &flat);
    Test_Check(turn.x == 0.0f && turn.y == 0.0f && turn.z == 0.0f && turn.w == 1.0f, "a level floor gives no tilt");
    Region_GetNodeNormal(&normal, nullptr);
    Test_Check(normal.x == 0.0f && normal.y == 1.0f && normal.z == 0.0f, "no polygon has the up normal");
    Region_GetNodeEdgeCross(&normal, nullptr);
    Test_Check(normal.x == 0.0f && normal.y == 1.0f && normal.z == 0.0f, "no polygon has the up edge cross");
    Region_GetCachedCeilingNormal(&normal, nullptr);
    Test_Check(normal.x == 0.0f && normal.y == -1.0f && normal.z == 0.0f, "no polygon has the down ceiling");

    Test_Check(near_value(Region_GetTriangleEdgeAngle(&flat, 0), -1.5708f), "an edge along +z");
    Test_Check(near_value(fabsf(Region_GetTriangleEdgeAngle(&flat, 2)), 3.1416f), "the last edge wraps to corner 0");
    Test_Check(Region_GetTriangleEdgeAngle(&speck, 2) == 0.0f, "an edge with no length has no angle");
}

static void test_bounds(void) {
    CVector3 points[3] = {{FLT_MAX, -FLT_MAX, 0.0f}, {-FLT_MAX, FLT_MAX, -0.0f}, {NAN, NAN, NAN}};
    f32 box[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
    f32 flat_box[4] = {1.0f, 2.0f, 3.0f, 4.0f};

    Region_ComputePointBounds(box, 0, points);
    Region_ExpandPointBounds(box, 0, points);
    Region_ExpandPointBounds(box, -1, points);
    Region_ComputeHorizontalBounds(flat_box, 0, points);
    Gregion_ExpandHorizontalBounds(flat_box, 0, points);
    Gregion_ExpandHorizontalBounds(flat_box, INT32_MIN, points);
    Test_Check(box[0] == 1.0f && box[5] == 6.0f, "no points leave a box alone");
    Test_Check(flat_box[0] == 1.0f && flat_box[3] == 4.0f, "no points leave a flat box alone");

    Region_ComputePointBounds(box, 1, points);
    Test_Check(box[0] == FLT_MAX && box[3] == FLT_MAX && box[1] == -FLT_MAX && box[4] == -FLT_MAX,
               "one point is both corners");
    Region_ComputePointBounds(box, 2, points);
    Test_Check(box[0] == -FLT_MAX && box[1] == -FLT_MAX && box[3] == FLT_MAX && box[4] == FLT_MAX,
               "the farthest points span the box");
    Region_ExpandPointBounds(box, 1, &points[2]);
    Test_Check(box[0] == -FLT_MAX && box[3] == FLT_MAX && box[2] == 0.0f, "a point that is no number widens nothing");

    Region_ComputeHorizontalBounds(flat_box, 1, points);
    Test_Check(flat_box[0] == FLT_MAX && flat_box[1] == 0.0f && flat_box[2] == FLT_MAX, "one point flat box");
    Region_ComputeHorizontalBounds(flat_box, 2, points);
    Test_Check(flat_box[0] == -FLT_MAX && flat_box[2] == FLT_MAX, "two points span the flat box");
    Gregion_NoOperation();
}

static void test_colors(void) {
    u8 red = 0;
    u8 green = 0;
    u8 blue = 0;

    Gregion_DesaturateColor(0, 255, 0, 1, &red, &green, &blue);
    Test_Check(red == 255 && green == 0 && blue == 1, "no desaturation copies the colour");
    Gregion_DesaturateColor(100, 255, 0, 1, &red, &green, &blue);
    Test_Check(red == 255 && green == 255 && blue == 255, "full desaturation is the brightest grey");
    Gregion_DesaturateColor(50, 200, 100, 0, &red, &green, &blue);
    Test_Check(red == 200 && green == 150 && blue == 100, "half desaturation is half way");

    Gregion_DarkenColor(0, 255, 1, 0, &red, &green, &blue);
    Test_Check(red == 255 && green == 1 && blue == 0, "no darkening copies the colour");
    Gregion_DarkenColor(50, 200, 100, 0, &red, &green, &blue);
    Test_Check(red == 100 && green == 50 && blue == 0, "half darkening halves");
    Gregion_DarkenColor(100, 255, 255, 255, &red, &green, &blue);
    Test_Check(red == 0 && green == 0 && blue == 0, "full darkening is black");

    Gregion_ShiftColorHue(0, 1, 2, 3, &red, &green, &blue);
    Test_Check(red == 1 && green == 2 && blue == 3, "no shift copies the colour");
    Gregion_ShiftColorHue(127, 0, 0, 0, &red, &green, &blue);
    Test_Check(red == 0 && green == 0 && blue == 0, "black stays black");
    Gregion_ShiftColorHue(85, 255, 0, 0, &red, &green, &blue);
    Test_Check(red == 0 && green == 0 && blue == 255, "a third forward turns red to blue");
    Gregion_ShiftColorHue((u8)-85, 255, 0, 0, &red, &green, &blue);
    Test_Check(red == 0 && green == 255 && blue == 0, "a third back turns red to green");
    Gregion_ShiftColorHue((u8)-128, 255, 0, 0, &red, &green, &blue);
    Test_Check(red == 0 && green == 255 && blue == 0, "the lowest shift keeps the brightness");
    Gregion_ShiftColorHue(127, 255, 0, 0, &red, &green, &blue);
    Test_Check(red == 0 && green == 0 && blue == 255, "the highest shift keeps the brightness");
}

static void test_region_records(void) {
    static char base[UINT16_MAX * 16 + 1];
    static CGameRegion extra[2];
    Packed packed = {.kind = UINT16_MAX, .flags = 0x8000, .first = {0, 1, UINT16_MAX},
                     .second = {0, 1, UINT16_MAX}, .mask = INT32_MIN};
    CGameRegion region;
    union {
        s32 words[4];
        f32 values[4];
    } scaled = {.words = {0, 1024, -1024, INT32_MIN}};

    Region_DecodePackedRegion(&region, &packed, base, 0, (char *)extra);
    Test_Check(region.kind == -1 && region.mask == INT32_MIN, "the header fields copy over");
    Test_Check(region.first[0] == base && region.first[1] == base + 16, "first offsets count 16 bytes");
    Test_Check(region.first[2] == base + (size_t)UINT16_MAX * 16, "the last first offset is no marker");
    Test_Check(region.second[0] == &extra[0] && region.second[1] == &extra[1], "second offsets count records");
    Test_Check(region.second[2] == nullptr, "0xFFFF is no neighbour");

    Region_ScaleWordsToFloats(&scaled);
    Test_Check(scaled.values[0] == 0.0f && scaled.values[1] == 30.0f && scaled.values[2] == -30.0f &&
                   scaled.values[3] == -62914560.0f,
               "the words scale to floats");
}

static void test_model_tree(void) {
    CVector3 corners[3] = {{0.0f, 1.0f, 0.0f}, {0.0f, 2.0f, 0.0f}, {0.0f, 3.0f, 0.0f}};
    CVector3 other_corners[3] = {{0.0f, 7.0f, 0.0f}, {0.0f, 7.0f, 0.0f}, {0.0f, 7.0f, 0.0f}};
    struct ModelTreeNode other = {
        .modelId = 0, .vertices = {&other_corners[0], &other_corners[1], &other_corners[2]}};
    struct ModelTreeNode node = {.modelId = UINT16_MAX, .flags = GROUP_FLAG,
                                 .vertices = {&corners[0], &corners[1], &corners[2]}};
    node.branches[0] = &node;
    node.branches[2] = &other;

    Region_SetNodeGroupFlag(nullptr);
    Region_ClearNodeGroupFlag(nullptr);
    Test_Check(Region_SetNodeGroupHeight(nullptr, -FLT_MAX) == -FLT_MAX, "no tree answers the height asked");

    Region_SetNodeGroupFlag(&node);
    Test_Check(node.flags == MARKED_GROUP_FLAGS && other.flags == 0, "a loop marks its own model once");
    Region_ClearNodeGroupFlag(&node);
    Test_Check(node.flags == GROUP_FLAG, "the mark clears");
    Region_SetNodeGroupFlag(&other);
    Test_Check(other.flags == 0, "a node outside a group is not marked");

    Test_Check(Region_SetNodeGroupHeight(&node, FLT_MAX) == FLT_MAX, "the height comes back");
    Test_Check(corners[0].y == FLT_MAX && corners[1].y == FLT_MAX && corners[2].y == FLT_MAX, "the model moves");
    Test_Check(other_corners[0].y == 7.0f, "another model stays");
}

/* A graph of at most NODES search nodes with its point and portal tables. */
typedef struct Graph {
    CNavData nav;
    NavigationSearchNode nodes[NODES];
    struct {
        s32 stride, count;
        NavigationPoint records[NODES];
    } points;
    struct {
        s32 stride, count;
        NavigationPortal records[2];
    } portals;
} Graph;

static void graph_init(Graph *graph, int nodes) {
    memset(graph, 0, sizeof *graph);
    graph->points.stride = (s32)sizeof graph->points.records[0];
    graph->points.count = nodes;
    graph->portals.stride = (s32)sizeof graph->portals.records[0];
    for (int i = 0; i < nodes; ++i) {
        graph->nodes[i].key = i;
        graph->nodes[i].next = i + 1 < nodes ? &graph->nodes[i + 1] : nullptr;
    }
    graph->nav.points = &graph->points;
    graph->nav.m_nNavNodes = nodes;
    graph->nav.m_pusNavLinks = &graph->portals;
    graph->nav.nodes = nodes > 0 ? graph->nodes : nullptr;
    Route_ClearGoalList(&graph->nav);
}

static void test_search_nodes(void) {
    static Graph graph;

    graph_init(&graph, 0);
    Test_Check(Nav_HasOpenSearchNodes(&graph.nav) == 0, "an empty graph has no open node");
    Test_Check(Nav_TakeLowestCostOpenNode(&graph.nav) == nullptr, "an empty graph gives no node");
    Test_Check(graph.nav.m_nGoalList[0] == -1 && graph.nav.m_nGoalList[GOALS - 1] == -1, "the goal list is clear");

    graph_init(&graph, 1);
    NavigationSearchNode *node = &graph.nodes[0];
    Test_Check(Nav_OpenSearchNode(node) == 1 && Nav_IsSearchNodeOpen(node) == 1, "the node opens");
    Test_Check(Nav_IsSearchNodeClosed(node) == 0 && Nav_HasOpenSearchNodes(&graph.nav) == 1, "it is not closed");
    Test_Check(Nav_TakeLowestCostOpenNode(&graph.nav) == node, "the one open node is taken");
    Test_Check(Nav_TakeLowestCostOpenNode(&graph.nav) == nullptr, "it is taken once");
    Nav_CloseSearchNode(node);
    Test_Check(Nav_IsSearchNodeClosed(node) == 1 && Nav_IsSearchNodeOpen(node) == 0, "the node closes");
    Nav_ClearSearchNodeStatus(node);
    Test_Check(Nav_IsSearchNodeClosed(node) == 0 && Nav_IsSearchNodeOpen(node) == 0, "the status clears");

    graph_init(&graph, NODES);
    for (int i = 0; i < NODES; ++i) {
        graph.nodes[i].total = FLT_MAX;
        Nav_OpenSearchNode(&graph.nodes[i]);
    }
    Test_Check(Nav_TakeLowestCostOpenNode(&graph.nav) == &graph.nodes[0], "equal costs take the first");
    graph.nodes[2].total = 0.0f;
    Test_Check(Nav_TakeLowestCostOpenNode(&graph.nav) == &graph.nodes[2], "the lowest cost wins");

    graph_init(&graph, 1);
    for (int i = 0; i < GOALS; ++i) {
        Nav_AddGoalNode(&graph.nav, 0);
    }
    Test_Check(graph.nav.m_nGoalList[GOALS - 1] == 0 && graph.nodes[0].goal == 1, "a goal fills every free slot");
    Nav_AddGoalNode(&graph.nav, INT32_MAX);
    Test_Check(graph.nav.m_nGoalList[GOALS - 1] == 0, "a full list takes no more");
}

static void test_routes(void) {
    static Graph graph;
    s32 route[3];

    graph_init(&graph, 0);
    graph.nav.result = 5;
    Route_SearchPathByKey(&graph.nav, 0);
    Test_Check(graph.nav.result == -1, "an empty graph reaches nothing");
    Route_ReconstructSearchPath(&graph.nav, route, 3);
    Test_Check(route[0] == -1 && route[2] == -1, "and has no route");

    graph_init(&graph, 1);
    Route_SearchSingleGoalPath(&graph.nav, 0, 0);
    Route_ReconstructSearchPath(&graph.nav, route, 3);
    Test_Check(graph.nav.result == 0 && route[0] == 0 && route[1] == -1, "a start on its goal is that one node");
    Route_SearchPathByKey(&graph.nav, INT32_MIN);
    Test_Check(graph.nav.result == -1, "an unknown start reaches nothing");

    graph_init(&graph, NODES);
    graph.points.records[0].position = (CVector3){-1.0e18f, 0.0f, 0.0f};
    graph.points.records[2].position = (CVector3){1.0e18f, 0.0f, 0.0f};
    Route_SearchSingleGoalPath(&graph.nav, 0, 2);
    Test_Check(graph.nav.result == -1, "nodes without links are unreachable");

    graph.portals.records[0] = (NavigationPortal){.first = 0, .second = 1};
    graph.portals.records[1] = (NavigationPortal){.first = 1, .second = 2};
    graph.portals.count = 2;
    graph.nav.m_nNavLinks = 2;
    Route_SearchSingleGoalPath(&graph.nav, 0, 2);
    Route_ReconstructSearchPath(&graph.nav, route, 3);
    Test_Check(graph.nav.result == 2 && route[0] == 1 && route[1] == 2 && route[2] == -1,
               "far finite points still route");
    Route_ReconstructSearchPath(&graph.nav, route, 1);
    Test_Check(route[0] == 1, "a short route keeps the nearest node");
    Route_SearchSingleGoalPath(&graph.nav, 2, 0);
    Test_Check(graph.nav.result == -1, "one way links do not lead back");
}

static void test_tables(void) {
    union {
        RouteRelationBytes header;
        u8 bytes[sizeof(RouteRelationBytes) + 18];
    } table = {0};
    CNavData nav = {.m_nNavNodes = 3, .links = &table};

    for (size_t i = 0; i < 18; ++i) {
        table.bytes[sizeof(RouteRelationBytes) + i] = (u8)(i + 1);
    }
    table.header.stride = 1;
    Test_Check(Route_GetRouteRelation(&nav, 0, 0) == 1 && Route_GetRouteRelation(&nav, 2, 2) == 9, "the corners");
    table.header.stride = 2;
    Test_Check(Route_GetRouteRelation(&nav, 2, 2) == 17, "the stride spaces the entries");

    Test_Check(!Nav_IsPickupObjectInPairCategory(1721) && Nav_IsPickupObjectInPairCategory(1722), "pair start");
    Test_Check(Nav_IsPickupObjectInPairCategory(1723) && !Nav_IsPickupObjectInPairCategory(1724), "pair end");
    Test_Check(!Nav_IsPickupObjectInSixEntryCategory(3011) && Nav_IsPickupObjectInSixEntryCategory(3012),
               "six start");
    Test_Check(Nav_IsPickupObjectInSixEntryCategory(3017) && !Nav_IsPickupObjectInSixEntryCategory(3018), "six end");
    Test_Check(!Nav_IsPickupObjectInPairCategory(INT32_MIN) && !Nav_IsPickupObjectInSixEntryCategory(INT32_MAX),
               "the integer limits are in neither");
}

int main(void) {
    test_polygons();
    test_bounds();
    test_colors();
    test_region_records();
    test_model_tree();
    test_search_nodes();
    test_routes();
    test_tables();
    puts("region and nav edges: pass");
    return 0;
}
