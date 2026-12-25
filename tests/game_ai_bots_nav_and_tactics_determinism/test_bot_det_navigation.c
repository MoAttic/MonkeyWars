/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How a bot gets there: path search over the portal graph, route costs, roam goals, patrol points
 * and the matrix. */
#include "bot_world.h"

#include <string.h>

extern void Route_SearchSingleGoalPath(void *graph, s32 start, s32 goal);
extern void Route_ReconstructSearchPath(void *graph, s32 *output, s32 count);
extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(void *graph);
extern void Nav_AddGoalNode(CNavData *graph, int id);
extern void Route_SearchPathByKey(void *graph, s32 start);
extern s32 Portal_CollectDirectedNeighbors(CNavData *graph, s32 node, s32 preferred, s32 *out,
                                           s32 reverse);
extern s32 Portal_FindPortalRoute(CNavData *graph, s32 start, u8 kind, s32 depth);
extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *point);
extern s32 Nav_RebuildRequestedGoalRoute(void *brain);
extern void Nav_ChooseNewRoamingGoal(void *brain);
extern void Nav_SelectFlaggedRoamingGoal(void *brain);
extern void Nav_UpdatePatrolRoute(SharedPlayer *player);
extern void Nav_ResetPatrolRouteSelection(SharedPlayer *player);

enum { STEPS = 8 };

static s32 route[STEPS];

/** Searches from one node to another and returns the node count of the route, or -1 when the goal
 * is unreachable. */
static int search(int start, int goal) {
    int count = 0;
    Route_SearchSingleGoalPath(&g_navigationGraph, start, goal);
    Route_ReconstructSearchPath(&g_navigationGraph, route, STEPS);
    if (g_navigationGraph.result == -1)
        return -1;
    while (count < STEPS && route[count] != -1)
        ++count;
    return count;
}

static bool route_visits(int node) {
    for (int i = 0; i < STEPS; ++i)
        if (route[i] == node)
            return true;
    return false;
}

static void set_flags(int node, u32 flags) {
    bot_points.records[node].attributes = flags << 16U;
}

static void test_paths(int fill) {
    Bot_WorldInit(fill, 1, 1);
    Test_Check(search(0, 3) == 3 && route[0] == 1 && route[1] == 2 && route[2] == 3,
               "a straight row is walked");
    Test_Check(search(0, 15) == 6 && route[5] == 15, "a corner to corner route is six steps");

    set_flags(1, NODE_AVOID);
    Test_Check(search(0, 3) == 5 && !route_visits(1) && route[4] == 3,
               "a costly node is walked around");
    set_flags(4, NODE_AVOID);
    Test_Check(search(0, 3) == 3, "it is taken when every way out costs the same");

    Bot_WorldInit(fill, 1, 1);
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
    Nav_AddGoalNode(&g_navigationGraph, 3);
    bot_nodes[2].extra = 100000.0f;
    Route_SearchPathByKey(&g_navigationGraph, 0);
    Route_ReconstructSearchPath(&g_navigationGraph, route, STEPS);
    Test_Check(route[4] == 3 && !route_visits(2), "an extra node cost moves the route");

    Bot_GridLinks(LINK_ONE_WAY);
    Test_Check(search(0, 15) == 6, "one way links lead forward");
    Test_Check(search(15, 0) == -1 && route[0] == -1, "and not back");

    Bot_GridLinks(LINK_TWO_WAY);
    for (int i = 0; i < bot_links.count; ++i)
        if (bot_links.records[i].first == 15 || bot_links.records[i].second == 15)
            bot_links.records[i].kind = LINK_CLOSED;
    Test_Check(search(0, 15) == -1, "a node behind closed links is unreachable");

    Bot_GridLinks(LINK_TWO_WAY);
    bot_links.records[0] = (NavigationPortal){0, 15, LINK_TELEPORT};
    Test_Check(search(0, 15) == 1 && route[0] == 15, "a teleport costs nothing");
}

static void test_neighbors(int fill) {
    s32 out[16];
    Bot_WorldInit(fill, 1, 1);
    Bot_GridLinks(LINK_ONE_WAY);
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 5, -1, out, 0) == 2 &&
                   out[0] == 6 && out[1] == 9,
               "forward neighbors follow the one way links");
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 5, -1, out, 1) == 2 &&
                   out[0] == 1 && out[1] == 4,
               "reverse neighbors come against them");
    Bot_GridLinks(LINK_TWO_WAY);
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 5, 15, out, 0) == 4 &&
                   (out[0] == 6 || out[0] == 9) && (out[3] == 1 || out[3] == 4),
               "a preferred node sorts the neighbors nearest first");

    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, LINK_TELEPORT, 8) == -1,
               "no portal of a kind, no route");
    for (int i = 0; i < bot_links.count; ++i)
        if (bot_links.records[i].first == 6 && bot_links.records[i].second == 7)
            bot_links.records[i].kind = LINK_TELEPORT;
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, LINK_TELEPORT, 8) == 6,
               "the portal node is found");
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, LINK_TELEPORT, 2) == -1,
               "but not past the depth");

    CVector3 point = {390.0f, 0.0f, 210.0f};
    Test_Check(Portal_FindNearestPointIndex(&g_navigationGraph, &point) == 6,
               "the nearest point wins");
    point = (CVector3){100.0f, 0.0f, 0.0f};
    Test_Check(Portal_FindNearestPointIndex(&g_navigationGraph, &point) == 0,
               "a tie goes to the lower index");
}

static void test_requested(int fill) {
    Bot_WorldInit(fill, 1, 1);
    AiController *brain = &bot_brains[0];
    brain->current = 0;
    brain->mode = brain->goal = 3;
    Test_Check(Nav_RebuildRequestedGoalRoute(brain) == 1 && brain->queue[0] == 1 &&
                   brain->queue[2] == 3 && brain->routeGoal == 3,
               "a requested goal is routed and committed");
    Bot_GridLinks(LINK_ONE_WAY);
    brain->current = 15;
    brain->mode = brain->goal = 1;
    brain->routeGoal = -1;
    Nav_RebuildRequestedGoalRoute(brain);
    Test_Check(brain->queue[0] == -1 && brain->routeGoal == -1,
               "an unreachable request leaves no route");
}

static void test_roaming(int fill) {
    Bot_WorldInit(fill, 1, 9);
    AiController *brain = &bot_brains[0];
    for (int i = 0; i < 100; ++i) {
        const s32 before = brain->goal;
        for (int node = 0; node < BOT_NODES; ++node)
            set_flags(node, node % 2 ? NODE_AVOID : 0);
        Nav_ChooseNewRoamingGoal(brain);
        Test_Check(brain->goal == brain->mode && brain->goal >= 0 && brain->goal < BOT_NODES,
                   "a goal in the graph");
        Test_Check(brain->goal == before || brain->goal % 2 == 0,
                   "an avoided node is never a new goal");
    }
    for (int node = 0; node < BOT_NODES; ++node)
        set_flags(node, node == 7 || node == 11 ? NODE_ROAM : 0);
    for (int i = 0; i < 20; ++i) {
        Nav_SelectFlaggedRoamingGoal(brain);
        Test_Check((brain->goal == 7 || brain->goal == 11) && brain->mode == brain->goal,
                   "a flagged roam node");
    }
    g_navigationGraph.m_nNavNodes = 1;
    Nav_ChooseNewRoamingGoal(brain);
    Test_Check(brain->goal == 1 && brain->mode == 1,
               "a one node graph names node one, as the cartridge does");
}

static void one_route(void) {
    static s32 routes = 1;
    g_world.routeCount = &routes;
}

static void test_patrol(int fill) {
    Bot_WorldInit(fill, 1, 1);
    one_route();
    AiController *brain = &bot_brains[0];
    Nav_ResetPatrolRouteSelection(&bot_players[0]);
    Test_Check(brain->patrolRoute == -1 && brain->handlerIndex == 0,
               "a reset patrol has no route yet");

    static const int stops[] = {3, 12, 15, 3};
    brain->state = 0;
    for (int stop = 0; stop < 4; ++stop) {
        brain->current = stop ? stops[stop - 1] : 0;
        bot_players[0].actor.position0 = Bot_NodePosition(brain->current);
        Nav_UpdatePatrolRoute(&bot_players[0]);
        Test_Check(brain->patrolRoute == 0 && brain->patrolRoutePosition == stop % 3,
                   "the patrol moves along its route");
        Test_Check(brain->mode == stops[stop], "toward the node of its waypoint");
    }

    Bot_WorldInit(fill, 1, 1);
    static s32 no_routes;
    g_world.routeCount = &no_routes;
    Nav_ResetPatrolRouteSelection(&bot_players[0]);
    Nav_UpdatePatrolRoute(&bot_players[0]);
    Test_Check(bot_brains[0].patrolRoute == -2 && bot_brains[0].patrolRoutePosition == -1,
               "a level without routes patrols random nodes");
}

/* Bots patrol and search a graph whose link kinds and node costs change as they go. */
static BotDigest wander(int fill, int hz, uint64_t seed) {
    static const u8 kinds[] = {LINK_TWO_WAY, LINK_ONE_WAY, LINK_TELEPORT, LINK_CLOSED, 4, 7};
    BotDigest digest = Bot_DigestStart();
    Bot_WorldInit(fill, 4, seed);
    one_route();
    for (int i = 0; i < 4; ++i) {
        Nav_ResetPatrolRouteSelection(&bot_players[i]);
        bot_brains[i].state = 0;
    }
    g_frameElapsedTime = 60.0f / (f32)hz;
    for (int tick = 0; tick < hz; ++tick) {
        const int bot = tick % 4;
        AiController *brain = &bot_brains[bot];
        Bot_PoisonStack(fill);
        const int link = Graphu64_NextRandom() % bot_links.count;
        bot_links.records[link].kind = kinds[Graphu64_NextRandom() % (tick % 8 ? 2 : 6)];
        set_flags(Graphu64_NextRandom() % BOT_NODES, Graphu64_NextRandom() % 4 ? 0 : NODE_AVOID);
        CVector3 *position = &bot_players[bot].actor.position0;
        brain->previous = brain->current;
        brain->current = Portal_FindNearestPointIndex(&g_navigationGraph, position);
        Nav_UpdatePatrolRoute(&bot_players[bot]);
        const s32 next = brain->queue[0];
        if (next >= 0)
            *position = Bot_NodePosition(next);
        const int length = search(brain->current, Graphu64_NextRandom() % BOT_NODES);
        Bot_DigestWord(&digest, (uint32_t)length);
        for (int i = 0; i < STEPS; ++i)
            Bot_DigestWord(&digest, (uint32_t)route[i]);
        Bot_DigestBrain(&digest, bot);
    }
    return digest;
}

int main(void) {
    static const int fills[] = {BOT_FILL_A, BOT_FILL_B};
    for (int i = 0; i < 2; ++i) {
        test_paths(fills[i]);
        test_neighbors(fills[i]);
        test_requested(fills[i]);
        test_roaming(fills[i]);
        test_patrol(fills[i]);
    }
    Bot_Matrix("bot_det_navigation", wander);
    return 0;
}
