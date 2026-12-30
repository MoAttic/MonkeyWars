/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bot portal search, route costs, ballistic aim, patrol and roam over the real units, fed with
 * empty, cyclic, disconnected and out-of-range graphs, degenerate arcs and several call rates. */
#include "COMMON/ACTORREC.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

enum { NODES = 40, LINKS = 80, TWO_WAY = 1, ONE_WAY = 2, TELEPORT = 9, BLOCKED = 10 };

CNavData g_navigationGraph;
Shared_World g_world;
CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult *g_collisionCurrentActor;
float g_portalEstimateEmptyDistance = -1.0f;
float g_portalExitEstimateEmptyDistance = -1.0f;
float g_portalSearchEmptyTotal = -1.0f;
float g_portalSearchInitialMinimum = -1.0f;
float g_portalFlaggedNodeCost = 51200.0f;
float g_portalResetSearchValue = -1.0f;
float g_portalRelatedGoalDefaultValue = -1.0f;
float g_portalFirstGoalEmptyDistance = 1e9f;
float g_portalRelatedGoalEmptyDistance = 1e7f;
float g_linkedActorNodeDefaultCost = 51200.0f;
float g_navigationNodeTickCostScale = 10.24f;
float g_pickupCategoryNodeCost = -614.4f;
float g_patrolGoalArrivalDistance = 102.4f;
float g_ballisticInverseDistanceScale = 1.0f;
float g_ballisticArcSampleRate = 4.0f / 3.0f;
float g_ballisticAccelerationScale = 0.5f;

s32 Portal_CollectDirectedNeighbors(CNavData *, s32, s32, s32 *, s32);
s32 Portal_FindPortalRoute(CNavData *, s32, u8, s32);
s32 Portal_SearchRelatedGoalPath(CNavData *, s32, s32, void *);
s32 Portal_FindNearestPointIndex(CNavData *, void *);
int Portal_FindLinkIndex(CNavData *, int, int);
s32 Portal_CollectIncidentLinks(CNavData *, s32, s32 *, s32 *);
void Portal_ResetSearchState(CNavData *);
void Portal_SearchPath(CNavData *, NavigationSearchNode *);
void Route_SearchSingleGoalPath(void *, s32, s32);
void Route_SearchPathByKey(void *, s32);
void Route_ReconstructSearchPath(void *, s32 *, s32);
void Route_ClearGoalList(void *);
void Nav_AddGoalNode(CNavData *, int);
void *Nav_TakeLowestCostOpenNode(void *);
s32 Nav_HasOpenSearchNodes(CNavData *);
s32 Nav_UpdateRouteIntermediateGoal(AiController *);
void Nav_SetLinkedActorNodeCosts(char *);
void Nav_AccumulateNodeTickCosts(void);
void Nav_AddPickupCategoryCosts(void);
s32 Nav_RefineBallisticAim(AiController *);
s32 Nav_IsBallisticArcObstructed(AiController *, f32, f32);
void Nav_UpdatePatrolRoute(SharedPlayer *);
void Nav_ResetPatrolRouteSelection(SharedPlayer *);
void Nav_InitRoamingWithJumps(SharedPlayer *);
void Nav_UpdateRoamingWithJumps(SharedPlayer *);
void Nav_ChooseNewRoamingGoal(void *);
void Nav_SelectFlaggedRoamingGoal(void *);

/* The vector helpers and the random source the units call. */
static u32 randomState;
s32 Graphu64_NextRandom(void) {
    randomState = randomState * 1103515245u + 12345u;
    return (s32)(randomState / 65536u % 32768u);
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}
f32 Graphu64_GetSquaredDistance(void *left, void *right) {
    CVector3 d;
    Graphu64_SubtractVectors(&d, left, right);
    return d.x * d.x + d.y * d.y + d.z * d.z;
}
f32 Graphu64_GetPointDistance(void *left, void *right) {
    return sqrtf(Graphu64_GetSquaredDistance(left, right));
}

/* ---- the graph ---- */

static struct {
    s32 stride, count;
    NavigationPoint records[NODES];
} points;
static struct {
    s32 stride, count;
    NavigationPortal records[LINKS];
} links;
static struct {
    s32 stride, reserved;
    u8 entries[NODES * NODES];
} visibility;
static NavigationSearchNode nodes[NODES];

static void add_link(int first, int second, int kind) {
    links.records[links.count++] = (NavigationPortal){(u16)first, (u16)second, (u8)kind};
    g_navigationGraph.m_nNavLinks = links.count;
}

/* count nodes 100 apart along x, and no links. */
static void build_nodes(int count) {
    memset(nodes, 0, sizeof nodes);
    memset(&visibility, 0, sizeof visibility);
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    points.stride = (s32)sizeof points.records[0];
    points.count = count;
    links.stride = (s32)sizeof links.records[0];
    links.count = 0;
    visibility.stride = 1;
    for (int i = 0; i < count; ++i) {
        points.records[i] = (NavigationPoint){{100.0f * (float)i, 0.0f, 0.0f}, 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < count ? &nodes[i + 1] : nullptr;
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.links = &visibility;
    g_navigationGraph.m_nNavNodes = count;
    g_navigationGraph.nodes = count ? nodes : nullptr;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
}

static void build_line(int count, int kind) {
    build_nodes(count);
    for (int i = 1; i < count; ++i)
        add_link(i - 1, i, kind);
}

static s32 search(int start, int goal) {
    Route_SearchSingleGoalPath(&g_navigationGraph, start, goal);
    return g_navigationGraph.result;
}

/* ---- portal search ---- */

static void test_empty_and_disconnected(void) {
    s32 route[4] = {7, 7, 7, 7}, found[8], edges[8];
    CVector3 where = {1.0f, 2.0f, 3.0f};

    build_nodes(0);
    Route_SearchPathByKey(&g_navigationGraph, 0);
    Test_Check(g_navigationGraph.result == -1, "an empty graph finds nothing");
    Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
    Test_Check(route[0] == -1 && route[3] == -1, "an empty graph gives an empty route");
    Test_Check(Portal_FindNearestPointIndex(&g_navigationGraph, &where) == -1,
               "an empty graph has no nearest point");
    Test_Check(Portal_FindLinkIndex(&g_navigationGraph, 0, 1) == -1, "an empty graph has no link");
    Test_Check(Portal_CollectIncidentLinks(&g_navigationGraph, 0, found, edges) == 0,
               "nor any incident link");
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 0, -1, found, 0) == 0,
               "nor any neighbour");
    Test_Check(Nav_HasOpenSearchNodes(&g_navigationGraph) == 0 &&
                   !Nav_TakeLowestCostOpenNode(&g_navigationGraph),
               "nor any open node");

    build_nodes(6);
    add_link(0, 1, TWO_WAY);
    add_link(1, 2, TWO_WAY);
    add_link(3, 4, TWO_WAY);
    Test_Check(search(0, 4) == -1, "a goal in another component is not reached");
    Test_Check(search(0, 5) == -1, "nor is a node with no link");
    Test_Check(search(5, 5) == 5, "a lone node reaches itself");
    Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
    Test_Check(route[0] == 5 && route[1] == -1, "start equal to goal gives that one node");
    Test_Check(search(-1, 2) == -1 && search(INT_MAX, 2) == -1 && search(INT_MIN, 2) == -1,
               "an out of range start finds nothing");
    Test_Check(Portal_FindLinkIndex(&g_navigationGraph, -1, INT_MAX) == -1,
               "out of range link ends match nothing");
}

static void test_cycles_and_link_kinds(void) {
    s32 route[4], found[16];

    /* A ring: the short way round wins, and the closed nodes of the cycle stop the search. */
    build_nodes(8);
    for (int i = 0; i < 8; ++i)
        add_link(i, (i + 1) % 8, TWO_WAY);
    for (int i = 0; i < 8; ++i) {
        float turn = 0.785398163f * (float)i;
        points.records[i].position = (CVector3){1000.0f * cosf(turn), 0.0f, 1000.0f * sinf(turn)};
    }
    Test_Check(search(0, 6) == 6, "a cycle is searched to the goal");
    Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
    Test_Check(route[0] == 7 && route[1] == 6 && route[2] == -1, "by its shorter side");

    build_nodes(8);
    for (int i = 0; i < 7; ++i)
        add_link(i, (i + 1) % 7, ONE_WAY);
    Test_Check(search(3, 7) == -1, "a one way cycle without the goal ends");

    /* A link from a node to itself that leads away from the searched route. */
    build_line(3, TWO_WAY);
    add_link(2, 2, TWO_WAY);
    Test_Check(search(0, 2) == 2, "a self loop on the goal does not stop the search");
    Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
    Test_Check(route[0] == 1 && route[1] == 2 && route[2] == -1, "and leaves its route alone");
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 2, -1, found, 0) == 3,
               "a two way self loop counts from both ends");

    build_line(4, ONE_WAY);
    Test_Check(search(3, 0) == -1 && search(0, 3) == 3, "one way links are one way");
    Test_Check(Portal_CollectDirectedNeighbors(&g_navigationGraph, 2, -1, found, 1) == 1 &&
                   found[0] == 1,
               "the reverse walk goes against them");

    build_line(4, BLOCKED);
    Test_Check(search(0, 1) == -1, "a blocked link kind is never taken");

    build_line(4, TELEPORT);
    points.records[3].position.x = 1e30f;
    Test_Check(search(0, 3) == 3, "a teleport costs no distance");
}

static void test_route_costs(void) {
    static const float costs[] = {0.0f, -1.0f, -1e30f, 1e30f, INFINITY, -INFINITY};
    s32 route[4];

    for (size_t c = 0; c < sizeof costs / sizeof costs[0]; ++c) {
        build_nodes(4);
        add_link(0, 1, TWO_WAY);
        add_link(0, 2, TWO_WAY);
        add_link(1, 3, TWO_WAY);
        add_link(2, 3, TWO_WAY);
        points.records[1].position = (CVector3){100.0f, 0.0f, 0.0f};
        points.records[2].position = (CVector3){100.0f, 0.0f, 10.0f};
        points.records[3].position = (CVector3){200.0f, 0.0f, 0.0f};
        Nav_AddGoalNode(&g_navigationGraph, 3);
        nodes[1].extra = costs[c];
        Route_SearchPathByKey(&g_navigationGraph, 0);
        Test_Check(g_navigationGraph.result == 3, "no node cost hides the goal");
        Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
        Test_Check(route[0] == (costs[c] > 1.0f ? 2 : 1) && route[1] == 3,
                   "a dear node is walked round");
        Test_Check(nodes[1].cost >= 0.0f, "a negative edge cost counts as zero");
    }

    build_nodes(3);
    add_link(0, 1, TWO_WAY);
    add_link(1, 2, TWO_WAY);
    for (int i = 0; i < 3; ++i)
        points.records[i].position = (CVector3){0.0f, 0.0f, 0.0f};
    Test_Check(search(0, 2) == 2, "coincident points still connect");

    build_line(4, TWO_WAY);
    for (int i = 0; i < 4; ++i)
        nodes[i].ticks = i - 1;
    Nav_AccumulateNodeTickCosts();
    Test_Check(nodes[0].extra < 0.0f && nodes[1].extra == 0.0f &&
                   fabsf(nodes[3].extra - 614.4f) < 0.01f,
               "tick costs follow the sign of the ticks");

    build_line(3, TWO_WAY);
    points.records[0].attributes = 0x10000u | 1722u;
    points.records[1].attributes = 0x10000u | 3018u;
    points.records[2].attributes = 3012u;
    Nav_AddPickupCategoryCosts();
    Test_Check(nodes[0].extra < 0.0f && nodes[1].extra == 0.0f && nodes[2].extra == 0.0f,
               "only a flagged pickup of a listed id is cheaper");

    build_nodes(0);
    Nav_AccumulateNodeTickCosts();
    Nav_AddPickupCategoryCosts();

    static SharedPlayer other;
    static AiController otherBot, bot;
    build_line(3, TWO_WAY);
    other.aiController = &otherBot;
    other.actor.behavior.animation = &other;
    otherBot.current = 2;
    bot.candidates[9] = &other.actor;
    Nav_SetLinkedActorNodeCosts((char *)&bot);
    Test_Check(nodes[2].extra == 51200.0f && nodes[1].extra == 0.0f,
               "another actor makes its node dear");
}

static void test_intermediate_goal_and_vision(void) {
    AiController bot = {0};
    build_line(4, TWO_WAY);
    bot.current = 0;
    bot.mode = 42;
    bot.fallback = -1;
    Test_Check(Nav_UpdateRouteIntermediateGoal(&bot) == 1 && bot.mode == 42,
               "no target node keeps the request");
    bot.fallback = 0;
    Test_Check(Nav_UpdateRouteIntermediateGoal(&bot) == 1 && bot.mode == 42,
               "nor does a reached one");
    bot.fallback = 3;
    visibility.entries[0 * 4 + 3] = 1;
    Test_Check(Nav_UpdateRouteIntermediateGoal(&bot) == 1 && bot.mode == 42,
               "a seen target keeps it too");

    /* Node 0 cannot see node 3, node 2 can: the bot heads for node 2. */
    visibility.entries[0 * 4 + 3] = 0;
    visibility.entries[2 * 4 + 3] = 1;
    Test_Check(Nav_UpdateRouteIntermediateGoal(&bot) == 1 && bot.mode == 2,
               "a hidden target gives a seeing node");

    visibility.entries[2 * 4 + 3] = 0;
    Test_Check(Portal_SearchRelatedGoalPath(&g_navigationGraph, 0, 3, &bot) == 3,
               "a target nothing sees is searched itself");
}

static void test_portal_route(void) {
    build_line(6, TWO_WAY);
    add_link(4, 5, 7);
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 4, 7, 4) == 4,
               "a start with the portal is the answer");
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, 200, 6) == -1,
               "a missing portal kind ends");

    build_nodes(5);
    for (int i = 0; i < 5; ++i)
        add_link(i, (i + 1) % 5, TWO_WAY);
    Test_Check(Portal_FindPortalRoute(&g_navigationGraph, 0, 200, 8) == -1,
               "a cycle ends at the depth limit");
}

/* ---- ballistic aim ---- */

static struct {
    s32 tag, count;
    u32 key;
} keys;
static struct {
    s32 tag, count;
    EffectEntry entry;
} records;
static BallisticParams params;
static float launchSpeed, launchGravity;
static int sweeps, sweepHit, rangeFound, resourceTag;
static CollisionResult sweptActor;

s32 Defs_FindSortedGroupRange(u32 *sorted, s32 count, u32 group, s32 *first, s32 *last) {
    (void)sorted, (void)count, (void)group;
    *first = *last = 0;
    return rangeFound;
}
void *GetPackSection(void *table, s32 index) {
    (void)table;
    return index == 1 ? (void *)&keys : index == 2 ? (void *)&records : (void *)&params;
}
f32 Rumble_SamplePackedFloatRange(s32 packed) {
    return packed == 1 ? launchSpeed : launchGravity;
}
s32 CCollision_SweepPoint(InstanceHdr *actor, CVector3 current, CVector3 desired, void *info) {
    (void)actor, (void)current, (void)desired, (void)info;
    ++sweeps;
    return sweepHit;
}

static SharedPlayer shooter;
static AiController gunner;

static void aim_at(int weapon, CVector3 target, float speed, float gravity) {
    memset(&shooter, 0, sizeof shooter);
    memset(&gunner, 0, sizeof gunner);
    memset(&sweptActor, 0, sizeof sweptActor);
    g_collisionCurrentActor = &sweptActor;
    g_world.batchSlotPool.resource = &resourceTag;
    params = (BallisticParams){.gravityLo = 2, .speedLo = 1};
    launchSpeed = speed;
    launchGravity = gravity;
    shooter.selectedWeapon = (s16)weapon;
    gunner.player = &shooter;
    gunner.targetPosition = target;
    rangeFound = 1;
    sweeps = sweepHit = 0;
}

static int refine_to_end(void) {
    for (int i = 1; i <= 200; ++i) {
        if (Nav_RefineBallisticAim(&gunner))
            return i;
    }
    return 0;
}

static void test_direct_aim(void) {
    static const struct {
        CVector3 target;
        float pitch;
    } cases[] = {
        {{0.0f, 0.0f, 0.0f}, 90.0f},     {{0.0f, 5.0f, 0.0f}, 90.0f}, {{0.0f, -5.0f, 0.0f}, -90.0f},
        {{100.0f, 100.0f, 0.0f}, 45.0f}, {{1e19f, 0.0f, 0.0f}, 0.0f},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        aim_at(0, cases[i].target, 100.0f, -10.0f);
        Test_Check(refine_to_end() == 1, "a direct weapon aims at once");
        Test_Check(fabsf(gunner.initialPitch - cases[i].pitch) < 0.01f,
                   "with the straight line pitch");
        Test_Check(gunner.trajectoryPending == 0 && gunner.pitchDelta == 0.0f, "and no correction");
    }
    aim_at(-1, (CVector3){NAN, 1.0f, 0.0f}, 100.0f, -10.0f);
    Test_Check(refine_to_end() == 1, "a NaN target ends at once for an unknown weapon");
}

static void test_arc_bisection(void) {
    static const CVector3 targets[] = {
        {100.0f, 10.0f, 0.0f},     {0.0f, 0.0f, 0.0f},  {0.0f, 500.0f, 0.0f},
        {0.0f, -500.0f, 0.0f},     {1e30f, 0.0f, 0.0f}, {1e19f, -1e19f, 1e19f},
        {NAN, 0.0f, 0.0f},         {0.0f, NAN, 0.0f},   {INFINITY, 0.0f, 0.0f},
        {100.0f, -INFINITY, 0.0f},
    };
    static const float speeds[] = {100.0f, 0.0f, NAN, 1e-20f};
    static const int weapons[] = {6, 9, 10, 12};

    for (size_t t = 0; t < sizeof targets / sizeof targets[0]; ++t) {
        for (size_t s = 0; s < sizeof speeds / sizeof speeds[0]; ++s) {
            for (size_t w = 0; w < sizeof weapons / sizeof weapons[0]; ++w) {
                /* A blocked sweep makes the longest search: every solution is rejected down the
                 * quadrants. */
                for (int hit = 0; hit < 2; ++hit) {
                    /* A target a hair away samples an unbounded arc, so only the exact coincidence
                     * is here. */
                    aim_at(weapons[w], targets[t], speeds[s], -10.0f);
                    sweepHit = hit;
                    int calls = refine_to_end();
                    Test_Check(calls > 0 && calls <= 80, "the aim search always ends");
                }
            }
        }
    }

    aim_at(10, (CVector3){100.0f, 10.0f, 0.0f}, 100.0f, -10.0f);
    Test_Check(refine_to_end() > 1 && gunner.trajectoryInitialized > 0,
               "a reachable target takes a few steps");
    float angle = gunner.targetPitch * 0.0174532942f;
    float height = tanf(angle) * 100.0f -
                   10.0f * 100.0f * 100.0f / (2.0f * 100.0f * 100.0f * cosf(angle) * cosf(angle));
    Test_Check(fabsf(height - 10.0f) <= 1.01f, "and the arc ends within a unit of it");

    aim_at(10, (CVector3){100.0f, 10.0f, 0.0f}, 100.0f, -10.0f);
    Test_Check(Nav_RefineBallisticAim(&gunner) == 0, "the first call sets the bounds");
    rangeFound = 0;
    Test_Check(Nav_RefineBallisticAim(&gunner) == 1 && gunner.trajectoryInitialized == 0,
               "missing physics gives up");

    gunner.trajectoryInitialized = INT_MAX;
    Test_Check(Nav_RefineBallisticAim(&gunner) == 1 && gunner.trajectoryInitialized == 0,
               "a stale counter resets");
    gunner.trajectoryInitialized = 21;
    Test_Check(Nav_RefineBallisticAim(&gunner) == 1 && gunner.trajectoryInitialized == 0,
               "so does the limit");
}

static void test_arc_obstruction(void) {
    aim_at(10, (CVector3){100.0f, 0.0f, 0.0f}, 100.0f, -10.0f);

    Test_Check(Nav_IsBallisticArcObstructed(nullptr, 100.0f, -10.0f) == 0,
               "no actor, no obstruction");
    gunner.distance = 0.0f;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 0,
               "a coincident target is clear");
    gunner.distance = 100.0f;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 0.0f, -10.0f) == 0 && sweeps == 0,
               "zero speed sweeps nothing");
    gunner.distance = 1e30f;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 0 && sweeps == 0,
               "nor does a huge range");

    gunner.distance = 100.0f;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 0 && sweeps == 2,
               "a clear arc is swept");
    sweepHit = 1;
    sweptActor.kind = 7;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 0, "hits of kind 7 pass");
    sweptActor.kind = 8;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 0, "hits of kind 8 pass");
    sweptActor.kind = 0;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 1, "anything else blocks");
    sweptActor.kind = INT_MIN + 100;
    Test_Check(Nav_IsBallisticArcObstructed(&gunner, 100.0f, -10.0f) == 1,
               "so does a nonsense kind");
}

/* ---- patrol and roam ---- */

static s32 routeCount;
static Clip clip;
static CVector3 routePoints[4];
static int steps;

Clip *Scene_GetPlatformRoute(Shared_World *set, s32 route) {
    (void)set, (void)route;
    return &clip;
}
void *Scene_GetPlatformRoutePoint(Shared_World *set, s32 route, s32 pos) {
    (void)set, (void)route;
    return &routePoints[pos];
}
void *Scaled_GetControllerPosition(AiController *bot) {
    return &((SharedPlayer *)bot->player)->actor.position0;
}
void Nav_SteerAlongRoute(AiController *bot) {
    (void)bot, ++steps;
}
void Nav_RunBehaviorHandler(AiController *bot) {
    (void)bot;
}
void Nav_UpdatePlayerSteering(AiController *bot) {
    (void)bot;
}
void Scaled_ResetBehaviorState(void *bot) {
    (void)bot;
}
void Nav_SetPickupGoalWeights(void *bot) {
    (void)bot;
}

static SharedPlayer walker;
static AiController walkerBot;
static Shared_PlayerSettingsRecord walkerRecord;

static void new_walker(void) {
    memset(&walker, 0, sizeof walker);
    memset(&walkerBot, 0, sizeof walkerBot);
    memset(&walkerRecord, 0, sizeof walkerRecord);
    walker.aiController = &walkerBot;
    walker.actor.behavior.animation = &walker;
    walker.record = &walkerRecord;
    walkerBot.player = &walker;
    steps = 0;
}

static void test_patrol(void) {
    build_line(4, TWO_WAY);
    for (int i = 0; i < 4; ++i)
        routePoints[i] = points.records[i].position;
    new_walker();
    Nav_ResetPatrolRouteSelection(&walker);
    Test_Check(walkerBot.patrolRoute == -1 && walkerBot.handlerIndex == 0, "reset drops the route");

    routeCount = 1;
    g_world.routeCount = &routeCount;
    clip.frames = 3;
    walkerBot.current = 2;
    Nav_UpdatePatrolRoute(&walker);
    Test_Check(walkerBot.patrolRoute == 0 && walkerBot.patrolRoutePosition == 0 &&
                   walkerBot.mode == 0,
               "the first route starts at its first point");

    /* Stand on each goal in turn: the position wraps at the route length. */
    for (int i = 1; i <= 7; ++i) {
        walkerBot.current = walkerBot.mode;
        walker.actor.position0 = points.records[walkerBot.mode].position;
        Nav_UpdatePatrolRoute(&walker);
        Test_Check(walkerBot.patrolRoutePosition == i % 3 && walkerBot.mode == i % 3,
                   "the route wraps");
    }

    walkerBot.current = walkerBot.mode;
    walker.actor.position0 = (CVector3){NAN, INFINITY, -INFINITY};
    int position = walkerBot.patrolRoutePosition;
    Nav_UpdatePatrolRoute(&walker);
    Test_Check(walkerBot.patrolRoutePosition == position, "a NaN position never arrives");

    routeCount = -5;
    new_walker();
    walkerBot.patrolRoute = -1;
    for (int i = 0; i < 200; ++i) {
        walkerBot.current = walkerBot.mode;
        walker.actor.position0 =
            walkerBot.mode >= 0 ? points.records[walkerBot.mode].position : (CVector3){0};
        Nav_UpdatePatrolRoute(&walker);
        Test_Check(walkerBot.patrolRoute == -2 && walkerBot.mode >= 0 && walkerBot.mode < 4,
                   "without routes it roams inside the graph");
    }
}

static void test_roam_goals(void) {
    build_line(8, TWO_WAY);
    for (int i = 0; i < 8; ++i)
        points.records[i].attributes = 0x04000000u;
    new_walker();
    walkerBot.goal = 5;
    Nav_ChooseNewRoamingGoal(&walkerBot);
    Test_Check(walkerBot.goal == 5 && walkerBot.mode == 5,
               "a graph of avoided nodes keeps the goal");

    points.records[3].attributes = 0;
    for (int i = 0; i < 200; ++i) {
        Nav_ChooseNewRoamingGoal(&walkerBot);
        Test_Check(walkerBot.mode == walkerBot.goal && (walkerBot.goal == 3 || walkerBot.goal == 5),
                   "only a node without the avoid flag is newly picked");
    }

    build_line(8, TWO_WAY);
    points.records[6].attributes = 0x08000000u;
    for (int i = 0; i < 50; ++i) {
        Nav_SelectFlaggedRoamingGoal(&walkerBot);
        Test_Check(walkerBot.goal == 6 && walkerBot.mode == 6, "the one flagged node is chosen");
    }
    walkerRecord.controlMode = 1;
    walkerRecord.character = 12;
    Nav_InitRoamingWithJumps(&walker);
    Test_Check(walkerBot.goal == 6 && walkerBot.jumpTimer == -1,
               "character 12 roams the flagged nodes");

    build_line(8, TWO_WAY);
    for (int i = 0; i < 50; ++i) {
        Nav_SelectFlaggedRoamingGoal(&walkerBot);
        Test_Check(walkerBot.goal >= 0 && walkerBot.goal < 8,
                   "with no flagged node the goal stays in range");
    }
}

/* The jump timer counts calls, so the jumps per second follow the call rate and the gap in calls
 * does not. */
static void test_roam_rates(void) {
    static const int rates[] = {1, 37, 984};
    build_line(8, TWO_WAY);
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        new_walker();
        Nav_InitRoamingWithJumps(&walker);
        int calls = rates[r] * 60, last = 0, jumps = 0;
        for (int i = 1; i <= calls; ++i) {
            walker.actionFlags = 0;
            walkerBot.current = walkerBot.goal; /* always arrived: a new goal each call */
            Nav_UpdateRoamingWithJumps(&walker);
            Test_Check(walkerBot.goal >= 0 && walkerBot.goal < 8 &&
                           walkerBot.mode == walkerBot.goal,
                       "the goal stays in the graph");
            Test_Check(walkerBot.jumpTimer >= 0 && walkerBot.jumpTimer <= 135,
                       "the jump timer stays bounded");
            if ((u32)walker.actionFlags & 0x10u) {
                Test_Check(last == 0 || (i - last >= 46 && i - last <= 136),
                           "jumps are 46 to 136 calls apart");
                last = i;
                ++jumps;
            }
        }
        Test_Check(jumps >= (calls - 136) / 136 && jumps <= calls / 46 + 1,
                   "the jump count follows the calls");
        Test_Check(steps == calls, "every call steers");
    }

    new_walker();
    walkerBot.jumpTimer = 1;
    walker.actionState = 15;
    Nav_UpdateRoamingWithJumps(&walker);
    Test_Check(walker.actionFlags == 0, "state 15 does not jump");
    walker.actionState = 0;
    walkerBot.jumpTimer = 1;
    walker.actor.motionState = 0x1000;
    Nav_UpdateRoamingWithJumps(&walker);
    Test_Check(walker.actionFlags == 0, "nor does a swimmer");
    walker.actor.motionState = 0;
    walkerBot.jumpTimer = 1;
    walkerBot.linkTraversalPhase = 1;
    Nav_UpdateRoamingWithJumps(&walker);
    Test_Check(walker.actionFlags == 0, "nor a bot busy on a link");
}

int main(void) {
    test_empty_and_disconnected();
    test_cycles_and_link_kinds();
    test_route_costs();
    test_intermediate_goal_and_vision();
    test_portal_route();
    test_direct_aim();
    test_arc_bisection();
    test_arc_obstruction();
    test_patrol();
    test_roam_goals();
    test_roam_rates();
    puts("nav portal and ballistic edges: pass");
    return 0;
}
