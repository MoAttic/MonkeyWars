/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bot route search: a level table counts its records and not its stride, a search that reaches no goal answers -1,
 * a route with no matching node stays empty, and a bot whose requested goal cannot be reached drops the request. */
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

enum { NODES = 70, LINKS = 80, QUEUE = 4, GOALS = 64, TWO_WAY = 1, ONE_WAY = 2 };

/* The words the game defines in its data units. */
CNavData g_navigationGraph;
Shared_World g_world;
float g_portalEstimateEmptyDistance = -1.0f;
float g_portalExitEstimateEmptyDistance = -1.0f;
float g_portalSearchEmptyTotal = -1.0f;
float g_portalSearchInitialMinimum = -1.0f;
float g_portalFlaggedNodeCost = 51200.0f;

void Portal_ResetSearchState(CNavData *graph);
void Portal_SearchPath(CNavData *graph, NavigationSearchNode *start);
void Route_ClearGoalList(void *graph);
void Route_SearchPathByKey(void *graph, s32 key);
void Route_ReconstructSearchPath(void *graph, s32 *output, s32 count);
void Nav_AddGoalNode(CNavData *graph, int id);
s32 Nav_RebuildRequestedGoalRoute(void *controller);

/* What the units call outside the search. No bot of this test asks for the extra node costs. */
void Nav_SetLinkedActorNodeCosts(void *controller) { (void)controller; }
void Nav_AccumulateNodeTickCosts(void) {}
void Nav_AddPickupCategoryCosts(void) {}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b)
{
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}
f32 Graphu64_GetPointDistance(void *left, void *right)
{
    CVector3 d;
    Graphu64_SubtractVectors(&d, left, right);
    return sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
}

/* The two level sections as the game holds them: a stride word, a count word, then the records. */
static struct { s32 stride, count; NavigationPoint records[NODES]; } points;
static struct { s32 stride, count; NavigationPortal records[LINKS]; } links;
static NavigationSearchNode nodes[NODES];

static void link_nodes(int first, int second, int kind)
{
    links.records[links.count++] = (NavigationPortal){(u16)first, (u16)second, (u8)kind};
}

/* A straight line of nodes 100 apart with a link of one kind from each to the next. */
static void build_line(int count, int kind)
{
    memset(nodes, 0, sizeof nodes);
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    points.stride = (s32)sizeof points.records[0];
    points.count = count;
    links.stride = (s32)sizeof links.records[0];
    links.count = 0;
    for (int i = 0; i < count; ++i) {
        points.records[i] = (NavigationPoint){{100.0f * (float)i, 0.0f, 0.0f}, 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < count ? &nodes[i + 1] : nullptr;
        if (i) link_nodes(i - 1, i, kind);
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavNodes = navigation_record_count((const NavigationBuffer *)&points);
    g_navigationGraph.m_nNavLinks = navigation_record_count((const NavigationBuffer *)&links);
    g_navigationGraph.nodes = nodes;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
}

static bool route_is(const s32 *route, s32 a, s32 b, s32 c, s32 d)
{
    return route[0] == a && route[1] == b && route[2] == c && route[3] == d;
}

static void test_record_count(void)
{
    const NavigationBuffer point_table = {.stride = 16, .count = 39};
    const NavigationBuffer link_table = {.stride = 6, .count = 69};
    Test_Check(offsetof(NavigationBuffer, count) == 4 && offsetof(NavigationBuffer, data) == 8, "the table header");
    Test_Check(navigation_record_count(&point_table) == 39, "a point table counts its points, not their size");
    Test_Check(navigation_record_count(&link_table) == 69, "a link table counts its links, not their size");
    Test_Check(navigation_record_count(nullptr) == 0, "a level without the section has no records");

    /* More nodes than a point has bytes: the far end is reached only when every record is counted. */
    s32 route[QUEUE];
    build_line(39, TWO_WAY);
    Nav_AddGoalNode(&g_navigationGraph, 38);
    Route_SearchPathByKey(&g_navigationGraph, 5);
    Test_Check(g_navigationGraph.result == 38, "a goal past node 16 is reached");
    Route_ReconstructSearchPath(&g_navigationGraph, route, QUEUE);
    Test_Check(route_is(route, 6, 7, 8, 9), "the route holds the next four nodes");
}

static void test_reconstruct(void)
{
    s32 route[QUEUE] = {1, 2, 3, 4};
    build_line(4, TWO_WAY);
    g_navigationGraph.result = -1;
    Route_ReconstructSearchPath(&g_navigationGraph, route, QUEUE);
    Test_Check(route_is(route, -1, -1, -1, -1), "a result of -1 gives an empty route");

    memset(route, 0, sizeof route);
    g_navigationGraph.result = 99;
    Route_ReconstructSearchPath(&g_navigationGraph, route, QUEUE);
    Test_Check(route_is(route, -1, -1, -1, -1), "a result no node has gives an empty route");

    memset(route, 0, sizeof route);
    g_navigationGraph.nodes = nullptr;
    g_navigationGraph.result = 0;
    Route_ReconstructSearchPath(&g_navigationGraph, route, QUEUE);
    Test_Check(route_is(route, -1, -1, -1, -1), "an empty node list gives an empty route");

    build_line(4, TWO_WAY);
    Nav_AddGoalNode(&g_navigationGraph, 2);
    Route_SearchPathByKey(&g_navigationGraph, 2);
    Route_ReconstructSearchPath(&g_navigationGraph, route, QUEUE);
    Test_Check(route_is(route, 2, -1, -1, -1), "a search that starts on its goal gives the goal");

    Portal_ResetSearchState(&g_navigationGraph);
    Nav_AddGoalNode(&g_navigationGraph, 2);
    Route_SearchPathByKey(&g_navigationGraph, 0);
    Route_ReconstructSearchPath(&g_navigationGraph, route, QUEUE);
    Test_Check(route_is(route, 1, 2, -1, -1), "a short route leaves out the start and ends in -1");

    memset(route, 0, sizeof route);
    Route_ReconstructSearchPath(&g_navigationGraph, route, 1);
    Test_Check(route_is(route, 1, 0, 0, 0), "a route of one place holds the next node and writes no further");
    Route_ReconstructSearchPath(&g_navigationGraph, route, 0);
    Test_Check(route_is(route, 1, 0, 0, 0), "a route of no place writes nothing");
}

static void test_search_without_goal(void)
{
    build_line(4, ONE_WAY);
    Nav_AddGoalNode(&g_navigationGraph, 0);
    g_navigationGraph.result = 3;
    Route_SearchPathByKey(&g_navigationGraph, 2);
    Test_Check(g_navigationGraph.result == -1, "a goal behind one way links clears the last result");

    g_navigationGraph.result = 3;
    Route_SearchPathByKey(&g_navigationGraph, -1);
    Test_Check(g_navigationGraph.result == -1, "a start no node has clears the last result");

    g_navigationGraph.result = 3;
    g_navigationGraph.nodes = nullptr;
    Route_SearchPathByKey(&g_navigationGraph, 0);
    Test_Check(g_navigationGraph.result == -1, "an empty node list clears the last result");
}

static void test_goal_list_full(void)
{
    build_line(NODES, TWO_WAY);
    for (int i = 1; i < NODES; ++i) Nav_AddGoalNode(&g_navigationGraph, i);
    Test_Check(g_navigationGraph.m_nGoalList[GOALS - 1] == GOALS, "the list keeps the first 64 goals");
    Test_Check(nodes[GOALS].goal == 1 && nodes[GOALS + 1].goal == 0, "a goal past the list is not marked");
}

static AiController bot_at(s32 current, s32 mode, s32 goal)
{
    AiController bot = {0};
    bot.current = current;
    bot.mode = mode;
    bot.goal = goal;
    bot.routeGoal = -1;
    for (int i = 0; i < QUEUE; ++i) bot.queue[i] = -1;
    return bot;
}

static void test_requested_route(void)
{
    AiController bot = bot_at(5, 1, 1);
    build_line(39, TWO_WAY);
    Test_Check(Nav_RebuildRequestedGoalRoute(&bot) == 1, "the handler is finished");
    Test_Check(route_is(bot.queue, 4, 3, 2, 1), "the bot has a route to its goal");
    Test_Check(bot.routeGoal == 1 && bot.mode == 1 && bot.goal == 1, "the request is committed");

    /* Every link leads up, so node 1 cannot be reached from node 5. */
    bot = bot_at(5, 1, 1);
    build_line(39, ONE_WAY);
    Test_Check(Nav_RebuildRequestedGoalRoute(&bot) == 1, "the handler is finished without a route");
    Test_Check(route_is(bot.queue, -1, -1, -1, -1), "no route is left to follow");
    Test_Check(bot.routeGoal == -1, "nothing is committed");
    Test_Check(bot.goal == bot.current && bot.mode == bot.current, "a roaming bot is free to pick another goal");

    bot = bot_at(5, 1, 7);
    build_line(39, ONE_WAY);
    (void)Nav_RebuildRequestedGoalRoute(&bot);
    Test_Check(bot.mode == 1 && bot.goal == 7 && bot.routeGoal == -1, "another behaviour keeps its request to try again");
}

int main(void)
{
    test_record_count();
    test_reconstruct();
    test_search_without_goal();
    test_goal_list_full();
    test_requested_route();
    puts("nav route: pass");
    return 0;
}
