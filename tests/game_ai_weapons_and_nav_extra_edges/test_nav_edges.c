/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Node costs, roaming goals and patrol routes of the computer player on small, large and empty
 * graphs. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

enum { MAX_NODES = 1337, ACTORS = 10 };

CNavData g_navigationGraph;
Shared_World g_world;
float g_linkedActorNodeDefaultCost = 512.0f;
float g_navigationNodeTickCostScale = 0.5f;
float g_pickupCategoryNodeCost = 64.0f;
float g_patrolGoalArrivalDistance = 100.0f;

s32 Nav_UpdateRouteIntermediateGoal(AiController *owner);
void Nav_SetLinkedActorNodeCosts(char *actor);
void Nav_AccumulateNodeTickCosts(void);
int Nav_IsSearchNodeOpen(void *node);
void Nav_AddPickupCategoryCosts(void);
void Nav_UpdateRoamingWithJumps(SharedPlayer *player);
void Nav_InitRoamingWithJumps(SharedPlayer *player);
void Nav_ChooseNewRoamingGoal(void *controller);
void Nav_SelectFlaggedRoamingGoal(void *controller);
void Nav_UpdatePatrolRoute(SharedPlayer *player);
void Nav_ResetPatrolRouteSelection(SharedPlayer *player);

static NavigationPoint points[MAX_NODES];
static NavigationSearchNode nodes[MAX_NODES];

static s32 randomValue;
static int randomCalls;
static int relation;
static int searches;
static int steps;
static float pointDistance;
static Clip route;
static int nearestCalls;

s32 Graphu64_NextRandom(void) {
    ++randomCalls;
    return randomValue;
}
s32 Route_GetRouteRelation(void *table, s32 from, s32 to) {
    (void)table, (void)from, (void)to;
    return relation;
}
s32 Portal_SearchRelatedGoalPath(void *graph, s32 key, s32 requested, void *owner) {
    (void)graph, (void)owner;
    ++searches;
    return key + requested;
}
void *Portal_FindSearchNode(void *graph, s32 key) {
    (void)graph;
    Test_Check(key >= 0 && key < MAX_NODES, "a search node inside the graph");
    return &nodes[key];
}
void *Portal_GetGraphPoint(void *graph, s32 index) {
    (void)graph;
    Test_Check(index >= 0 && index < MAX_NODES, "a graph point inside the graph");
    return &points[index];
}
int Nav_IsPickupObjectInPairCategory(u16 id) {
    return id == 1;
}
int Nav_IsPickupObjectInSixEntryCategory(u16 id) {
    return id == 2;
}
void Nav_RunBehaviorHandler(void *bot) {
    (void)bot, ++steps;
}
void Nav_SteerAlongRoute(void *bot) {
    (void)bot, ++steps;
}
void Nav_UpdatePlayerSteering(void *bot) {
    (void)bot, ++steps;
}
void Scaled_ResetBehaviorState(void *bot) {
    (void)bot;
}
Clip *Scene_GetPlatformRoute(Shared_World *world, s32 index) {
    (void)world, (void)index;
    return &route;
}
void *Scene_GetPlatformRoutePoint(Shared_World *world, s32 index, s32 position) {
    (void)world, (void)index;
    Test_Check(position >= 0 && position < route.frames, "a route position inside the route");
    return &points[position];
}
s32 Portal_FindNearestPointIndex(CNavData *graph, void *point) {
    (void)graph;
    ++nearestCalls;
    return (s32)((NavigationPoint *)point - points);
}
void *Scaled_GetControllerPosition(AiController *bot) {
    static CVector3 origin;
    (void)bot;
    return &origin;
}
f32 Graphu64_GetPointDistance(void *left, void *right) {
    (void)left, (void)right;
    return pointDistance;
}

static void build_graph(s32 count, u16 flags) {
    memset(nodes, 0, sizeof nodes);
    memset(points, 0, sizeof points);
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    for (int i = 0; i < MAX_NODES; ++i) {
        nodes[i].key = i;
        points[i].attributes = (u32)flags << 16U;
    }
    for (int i = 0; i + 1 < count; ++i)
        nodes[i].next = &nodes[i + 1];
    g_navigationGraph.m_nNavNodes = count;
    g_navigationGraph.nodes = count > 0 ? nodes : nullptr;
    randomValue = 0;
    randomCalls = 0;
    steps = 0;
}

static void test_intermediate_goal(void) {
    AiController bot = {0};
    build_graph(8, 0);
    bot.current = 3;
    bot.mode = -7;
    bot.fallback = -1;
    searches = 0;
    relation = 0;
    Test_Check(Nav_UpdateRouteIntermediateGoal(&bot) == 1 && bot.mode == -7,
               "no fallback leaves the goal");
    bot.fallback = 3;
    Nav_UpdateRouteIntermediateGoal(&bot);
    Test_Check(searches == 0 && bot.mode == -7, "standing on the fallback does not search");
    bot.fallback = 5;
    relation = 1;
    Nav_UpdateRouteIntermediateGoal(&bot);
    Test_Check(searches == 0, "a related pair needs no search");
    relation = 0;
    Nav_UpdateRouteIntermediateGoal(&bot);
    Test_Check(searches == 1 && bot.mode == 8, "an unrelated pair takes the search result");
}

static void test_linked_actor_costs(void) {
    static SharedPlayer players[ACTORS];
    static AiController others[ACTORS];
    const int counts[] = {0, 1, 4, ACTORS};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c) {
        AiController bot = {0};
        build_graph(32, 0);
        for (int i = 0; i < counts[c]; ++i) {
            /* Taken from the last slot down: empty slots before them are skipped. */
            const int slot = ACTORS - 1 - i;
            others[i].current = i * 3;
            players[i].aiController = &others[i];
            players[i].actor.behavior.animation = &players[i];
            bot.candidates[slot] = &players[i].actor;
        }
        Nav_SetLinkedActorNodeCosts((char *)&bot);
        int priced = 0;
        for (int i = 0; i < 32; ++i)
            priced += nodes[i].extra == 512.0f;
        Test_Check(priced == counts[c], "one priced node for each linked actor");
    }
}

static void test_tick_and_pickup_costs(void) {
    const s32 rates[] = {1, 37, 60, 984};
    build_graph(0, 0);
    Nav_AccumulateNodeTickCosts();
    Nav_AddPickupCategoryCosts();
    build_graph(419, 1);
    for (int i = 0; i < 419; ++i) {
        nodes[i].ticks = rates[i % 4];
        nodes[i].extra = 2.0f;
        points[i].attributes = (1U << 16U) | (u32)(i % 4);
    }
    Nav_AccumulateNodeTickCosts();
    for (int i = 0; i < 419; ++i)
        Test_Check(nodes[i].extra == 2.0f + (float)(rates[i % 4] * 30) * 0.5f,
                   "thirty per tick, scaled");
    Test_Check(nodes[419].extra == 0.0f, "the walk stops at the end of the list");
    for (int i = 0; i < 419; ++i)
        nodes[i].extra = 0.0f;
    points[5].attributes = 1u; /* object 1 without the pickup flag */
    Nav_AddPickupCategoryCosts();
    for (int i = 0; i < 419; ++i) {
        const bool pickup = i != 5 && (i % 4 == 1 || i % 4 == 2);
        Test_Check(nodes[i].extra == (pickup ? 64.0f : 0.0f),
                   "only flagged nodes of the two categories cost more");
    }
    const s32 states[] = {0, 1, 2, -1, INT32_MAX};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; ++i) {
        NavigationSearchNode node = {.open = states[i]};
        Test_Check(Nav_IsSearchNodeOpen(&node) == (states[i] == 1), "only state one is open");
    }
}

static void test_roaming_goal(void) {
    AiController bot = {0};
    for (s32 count = 0; count < 2; ++count) {
        build_graph(count, 0);
        bot.goal = 77;
        bot.mode = -7;
        Nav_ChooseNewRoamingGoal(&bot);
        Test_Check(randomCalls == 0 && bot.goal == bot.mode,
                   "a graph under two nodes draws nothing");
    }
    build_graph(MAX_NODES, 0);
    bot.goal = 0;
    randomValue = MAX_NODES * 3 + 1336;
    Nav_ChooseNewRoamingGoal(&bot);
    Test_Check(bot.goal == 1336 && bot.mode == 1336 && randomCalls == 1,
               "the last node of a large graph");

    build_graph(2, 0);
    bot.goal = 1;
    bot.mode = -7;
    randomValue = 1;
    Nav_ChooseNewRoamingGoal(&bot);
    Test_Check(randomCalls == 10 && bot.goal == 1 && bot.mode == 1,
               "ten draws of the same node give up");

    build_graph(16, 0x400);
    bot.goal = 9;
    randomValue = 4;
    Nav_ChooseNewRoamingGoal(&bot);
    Test_Check(randomCalls == 10 && bot.goal == 9 && bot.mode == 9,
               "a graph of excluded nodes keeps the goal");
}

static void test_flagged_goal(void) {
    AiController bot = {0};
    build_graph(419, 0);
    points[418].attributes = 0x800U << 16U;
    randomValue = INT32_MAX;
    Nav_SelectFlaggedRoamingGoal(&bot);
    Test_Check(bot.goal == 418 && bot.mode == 418, "the only flagged node wins any draw");
    /* Thirty two is as many as the choice list holds. */
    for (size_t i = 0; i < 32; ++i)
        points[i * 2].attributes = 0x800U << 16U;
    points[418].attributes = 0;
    randomValue = 31;
    Nav_SelectFlaggedRoamingGoal(&bot);
    Test_Check(bot.goal == 62 && bot.mode == 62, "the thirty second flagged node");
}

static void test_roaming_jump(void) {
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    static AiController bot;
    memset(&player, 0, sizeof player);
    build_graph(4, 0);
    bot = (AiController){.player = &player, .goal = 3};
    player.aiController = &bot;
    player.record = &record;
    Nav_InitRoamingWithJumps(&player);
    Test_Check(bot.jumpTimer == -1 && bot.handlerIndex == 0, "a new roam asks for a jump delay");

    const s32 draws[] = {0, 6, 7, INT32_MAX};
    for (size_t i = 0; i < sizeof draws / sizeof draws[0]; ++i) {
        randomValue = draws[i];
        bot.jumpTimer = -1;
        bot.current = 0;
        bot.goal = 1;
        Nav_UpdateRoamingWithJumps(&player);
        Test_Check(bot.jumpTimer == (draws[i] % 7 + 3) * 15, "three to nine times fifteen frames");
    }

    struct {
        s32 state, motion, phase;
        bool jumps;
    } const cases[] = {{0, 0, 0, true},       {15, 0, 0, false},    {0, 0x1000, 0, false},
                       {0, 0x2000, 0, false}, {0, 0x4000, 0, true}, {0, 0, 1, false}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        player.actionState = (s16)cases[i].state;
        player.actor.motionState = cases[i].motion;
        bot.linkTraversalPhase = cases[i].phase;
        player.actionFlags = 0;
        bot.jumpTimer = 1;
        bot.current = 0;
        bot.goal = 1;
        steps = 0;
        Nav_UpdateRoamingWithJumps(&player);
        Test_Check((((u32)player.actionFlags & 0x10U) != 0) == cases[i].jumps,
                   "the jump on expiry");
        Test_Check(bot.jumpTimer == 0 && steps == 3, "one think step");
    }

    /* A goal past the node count is replaced, and so is a reached one. */
    randomValue = 2;
    bot.current = 0;
    bot.goal = 4;
    Nav_UpdateRoamingWithJumps(&player);
    Test_Check(bot.goal == 2 && bot.mode == 2, "a goal past the graph is picked again");
    bot.current = 2;
    randomValue = 3;
    Nav_UpdateRoamingWithJumps(&player);
    Test_Check(bot.goal == 3, "a reached goal is picked again");

    record.controlMode = 1;
    record.character = 12;
    points[1].attributes = 0x800U << 16U;
    bot.current = 3;
    Nav_UpdateRoamingWithJumps(&player);
    Test_Check(bot.goal == 1, "the flagged roamer takes a flagged node");
}

static void test_patrol(void) {
    static SharedPlayer player;
    static AiController bot;
    static s32 routes;
    memset(&player, 0, sizeof player);
    player.actor.behavior.animation = &player;
    player.aiController = &bot;
    g_world.routeCount = &routes;

    build_graph(1337, 0);
    bot = (AiController){.current = 0, .handlerIndex = 5, .patrolRoute = 9};
    Nav_ResetPatrolRouteSelection(&player);
    Test_Check(bot.patrolRoute == -1 && bot.handlerIndex == 0, "a reset patrol has no route");
    routes = 0;
    randomValue = 1338;
    Nav_UpdatePatrolRoute(&player);
    Test_Check(bot.patrolRoute == -2 && bot.patrolRoutePosition == -1 && bot.mode == 1,
               "no routes roam at random");

    const s16 lengths[] = {1, 4};
    for (size_t n = 0; n < sizeof lengths / sizeof lengths[0]; ++n) {
        routes = 1;
        route.frames = lengths[n];
        bot.patrolRoute = -1;
        bot.current = 500;
        Nav_UpdatePatrolRoute(&player);
        Test_Check(bot.patrolRoute == 0 && bot.patrolRoutePosition == 0 && bot.mode == 0,
                   "the first route starts");
        bot.current = 0;
        pointDistance = 100.0f;
        nearestCalls = 0;
        Nav_UpdatePatrolRoute(&player);
        Test_Check(bot.patrolRoutePosition == 0 && nearestCalls == 0,
                   "the arrival distance itself is not there");
        pointDistance = nextafterf(100.0f, 0.0f);
        for (int leg = 1; leg <= lengths[n] * 2; ++leg) {
            bot.current = bot.mode;
            Nav_UpdatePatrolRoute(&player);
            Test_Check(bot.patrolRoutePosition == leg % lengths[n] && bot.mode == leg % lengths[n],
                       "each arrival advances and wraps");
        }
    }
}

int main(void) {
    test_intermediate_goal();
    test_linked_actor_costs();
    test_tick_and_pickup_costs();
    test_roaming_goal();
    test_flagged_goal();
    test_roaming_jump();
    test_patrol();
    return 0;
}
