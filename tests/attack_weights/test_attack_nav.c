/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The edges of the graph a bot walks to reach what it attacks: more links than a neighbor list holds, a link from a node
 * to itself, a node without a position, nodes the level lacks, more flagged nodes than a pick holds, a level of one node
 * or none, more pickup links than a selection holds, and a ballistic target on the shooter. The real units run. */
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { NODES = 90, LINKS = 100, STAGE_LINKS = AI_CANDIDATE_SLOTS + 4, ROOM = 64, TWO_WAY = 1, ONE_WAY = 2 };

s32 Portal_CollectDirectedNeighbors(CNavData *graph, s32 node, s32 preferred, s32 *out, s32 reverse);
s32 Portal_CollectIncidentLinks(CNavData *graph, s32 node, s32 *partners, s32 *indices);
s32 Portal_FindPortalRoute(CNavData *graph, s32 start, u8 kind, s32 depth);
void Portal_ResetSearchState(CNavData *graph);
void Route_ClearGoalList(void *graph);
void Route_SearchPathByKey(void *graph, s32 key);
void Route_ReconstructSearchPath(void *graph, s32 *output, s32 count);
s32 Route_GetRouteRelation(void *graph, s32 from, s32 to);
void Nav_AddGoalNode(CNavData *graph, int id);
void Nav_SelectFlaggedRoamingGoal(void *controller);
void Nav_ChooseNewRoamingGoal(void *controller);
void Nav_UpdatePatrolRoute(struct SharedPlayer *player);
s32 Nav_AdvancePickupRouteSelection(AiController *selection);
s32 Nav_IsBallisticArcObstructed(AiController *actor, f32 scale, f32 lateral);

/* The words the game defines in its data units. */
CNavData g_navigationGraph;
Shared_World g_world;
float g_portalEstimateEmptyDistance = -1.0f;
float g_portalExitEstimateEmptyDistance = -1.0f;
float g_portalSearchEmptyTotal = -1.0f;
float g_portalSearchInitialMinimum = -1.0f;
float g_portalFlaggedNodeCost = 51200.0f;
float g_portalFirstGoalEmptyDistance = 1e9f;
float g_portalRelatedGoalEmptyDistance = 1e7f;
float g_patrolGoalArrivalDistance = 100.0f;
float g_ballisticInverseDistanceScale = 1.0f;
float g_ballisticArcSampleRate = 1.3333f;
float g_ballisticAccelerationScale = 0.5f;
CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult *g_collisionCurrentActor;

/* The pickup stages after the one a case stops at, and the steps of a stage with a bot in reach, which none has. */
s32 Nav_FindSpecialLinkedCandidate(AiController *selection) { (void)selection; return 1; }
s32 Nav_ComputeScaledPointCentroid(AiController *selection) { (void)selection; return 1; }
void Graphu64_NormalizeVec3(CVector3 *vector) { (void)vector; }
void Graphu64_SubtractVectors(CVector3 *out, void *left, void *right)
{
    const CVector3 *a = left;
    const CVector3 *b = right;
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}

static s32 draws;
static s32 sweeps;

s32 Graphu64_NextRandom(void)
{
    return draws++;
}

f32 Graphu64_GetPointDistance(void *left, void *right)
{
    const CVector3 *a = left;
    const CVector3 *b = right;
    return sqrtf((a->x - b->x) * (a->x - b->x) + (a->y - b->y) * (a->y - b->y) + (a->z - b->z) * (a->z - b->z));
}

f32 Graphu64_GetSquaredDistance(void *left, void *right)
{
    const f32 distance = Graphu64_GetPointDistance(left, right);
    return distance * distance;
}

s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *info)
{
    (void)actor;
    (void)from;
    (void)to;
    (void)info;
    ++sweeps;
    return 0;
}

/* What a patrolling bot calls. */
void Nav_SteerAlongRoute(AiController *bot) { (void)bot; }
void Nav_RunBehaviorHandler(AiController *bot) { (void)bot; }
void Nav_UpdatePlayerSteering(AiController *bot) { (void)bot; }
void *Scaled_GetControllerPosition(AiController *bot) { (void)bot; return nullptr; }
void *Scene_GetPlatformRoute(Shared_World *world, s32 route) { (void)world; (void)route; return nullptr; }
void *Scene_GetPlatformRoutePoint(Shared_World *world, s32 route, s32 point)
{
    (void)world;
    (void)route;
    (void)point;
    return nullptr;
}

/* The two level sections as the game holds them: a stride word, a count word, then the records. */
static struct { s32 stride, count; NavigationPoint records[NODES]; } points;
static struct { s32 stride, count; NavigationPortal records[LINKS]; } links;
static NavigationSearchNode nodes[NODES];

static void link_nodes(int first, int second, int kind)
{
    links.records[links.count++] = (NavigationPortal){(u16)first, (u16)second, (u8)kind};
    g_navigationGraph.m_nNavLinks = links.count;
}

/* count nodes 100 apart on a line, with no link between them. */
static void build_nodes(int count)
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
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavNodes = count;
    g_navigationGraph.nodes = count ? nodes : nullptr;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
}

static void search(int from, int to, s32 route[4])
{
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
    Nav_AddGoalNode(&g_navigationGraph, to);
    Route_SearchPathByKey(&g_navigationGraph, from);
    Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
}

static void test_crowded_node(void)
{
    struct { s32 list[ROOM]; s32 after; } near = {.after = 1234}, edges = {.after = 4321};
    s32 route[4];

    build_nodes(NODES);
    for (int i = 1; i < NODES; ++i) link_nodes(0, i, TWO_WAY);
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 0, -1, near.list, 0) == ROOM && near.after == 1234,
               "a directed neighbor list stops at its room");
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 0, 3, near.list, 1) == ROOM && near.after == 1234,
               "so does a reversed one");
    Test_Check(Portal_CollectIncidentLinks(&g_navigationGraph, 0, near.list, edges.list) == ROOM && near.after == 1234 &&
                   edges.after == 4321,
               "and a list of incident links");
    search(1, 40, route);
    Test_Check(g_navigationGraph.result == 40 && route[0] == 0 && route[1] == 40, "a search passes a crowded node");
}

static void test_self_link(void)
{
    s32 route[4];

    build_nodes(4);
    link_nodes(0, 1, TWO_WAY);
    link_nodes(1, 1, TWO_WAY);
    link_nodes(1, 2, TWO_WAY);
    link_nodes(2, 3, TWO_WAY);
    search(0, 3, route);
    Test_Check(g_navigationGraph.result == 3 && route[0] == 1 && route[1] == 2 && route[2] == 3 && route[3] == -1,
               "a node linked to itself is no part of its own route");
}

static void test_node_without_position(void)
{
    s32 route[4];

    build_nodes(4);
    points.records[1].position.x = NAN;
    link_nodes(0, 1, TWO_WAY);
    link_nodes(1, 2, TWO_WAY);
    link_nodes(0, 2, TWO_WAY);
    link_nodes(2, 1, TWO_WAY);
    search(0, 3, route);
    Test_Check(g_navigationGraph.result == -1 && route[0] == -1, "a search over a node without a position ends");
    link_nodes(2, 3, ONE_WAY);
    search(0, 3, route);
    Test_Check(g_navigationGraph.result == 3 && route[0] == 2 && route[1] == 3, "and still finds the way round it");
}

static void test_portal_depth(void)
{
    build_nodes(3);
    link_nodes(0, 1, TWO_WAY);
    link_nodes(1, 2, TWO_WAY);
    link_nodes(2, 0, TWO_WAY);
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, 9, 0) == -1, "a search of no depth ends");
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, 9, -3) == -1, "and so does one below it");
}

static void test_missing_nodes(void)
{
    static struct { s32 stride, reserved; u8 entries[9]; } relation = {1, 0, {1, 1, 1, 1, 1, 1, 1, 1, 7}};
    s32 route[4];

    build_nodes(3);
    g_navigationGraph.links = &relation;
    Test_Check(Route_GetRouteRelation(&g_navigationGraph, 2, 2) == 7, "a relation is read from its row and column");
    Test_Check(Route_GetRouteRelation(&g_navigationGraph, -1, 2) == 0 &&
                   Route_GetRouteRelation(&g_navigationGraph, 0, -1) == 0 &&
                   Route_GetRouteRelation(&g_navigationGraph, 3, 0) == 0 &&
                   Route_GetRouteRelation(&g_navigationGraph, 0, 3) == 0,
               "a node the level lacks has no route");
    search(0, 0, route);
    route[0] = 11;
    Route_ReconstructSearchPath(&g_navigationGraph, route, 0);
    Test_Check(route[0] == 11, "a route without room is left alone");
}

static void test_roaming_picks(void)
{
    static AiController bot;

    build_nodes(NODES);
    for (int i = 0; i < NODES; ++i) points.records[i].attributes = 0x800U << 16U;
    draws = 31;
    Nav_SelectFlaggedRoamingGoal(&bot);
    Test_Check(bot.goal == 31 && bot.mode == 31, "a pick is over the first 32 flagged nodes");

    build_nodes(1);
    bot.goal = 5;
    Nav_ChooseNewRoamingGoal(&bot);
    Test_Check(bot.goal == 0 && bot.mode == 0, "a level of one node roams to that node");
}

static void test_patrol_without_nodes(void)
{
    static AiController bot;
    static SharedPlayer rider, body;

    build_nodes(0);
    bot.patrolRoute = -2;
    bot.mode = -1;
    bot.current = -1;
    rider.aiController = &bot;
    body.actor.behavior.animation = &rider;
    Nav_UpdatePatrolRoute(&body);
    Test_Check(bot.mode == -1, "a level without nodes gives a patrol no goal");
}

static void test_pickup_stage_room(void)
{
    static AiController selection;

    build_nodes(NODES);
    for (int i = 1; i <= STAGE_LINKS; ++i) link_nodes(0, i, 6);
    selection.word1C0 = 0;
    selection.node1BC = AI_CANDIDATE_SLOTS;
    selection.mode = 1;
    Test_Check(Nav_AdvancePickupRouteSelection(&selection) == 0 && selection.value1C8 == AI_CANDIDATE_SLOTS &&
                   selection.node1BC == AI_CANDIDATE_SLOTS + 1,
               "a selection takes no more stages than it holds");

    selection = (AiController){.word1C0 = 50, .node1BC = 1, .value1C8 = 1, .mode = 1};
    Test_Check(Nav_AdvancePickupRouteSelection(&selection) == 1 && selection.value1C8 == 0 && selection.node1BC == 21,
               "a selection whose node has no stage link is given up");
}

static void test_ballistic_on_the_shooter(void)
{
    static AiController bot;
    static SharedPlayer player;

    bot.player = &player;
    bot.distance = 1e-9f;
    bot.targetPitch = 0.0f;
    sweeps = 0;
    Test_Check(Nav_IsBallisticArcObstructed(&bot, 1000.0f, -1.0f) == 0 && sweeps > 0 && sweeps <= 4097,
               "a target on the shooter asks for a bounded number of sweeps");
}

int main(void)
{
    test_crowded_node();
    test_self_link();
    test_node_without_position();
    test_portal_depth();
    test_missing_nodes();
    test_roaming_picks();
    test_patrol_without_nodes();
    test_pickup_stage_room();
    test_ballistic_on_the_shooter();
    return 0;
}
