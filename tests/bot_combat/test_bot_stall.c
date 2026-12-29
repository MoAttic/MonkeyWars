/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A bot that hops against a corner stops hopping, steps to clear ground and takes another way. The real route search,
 * route steering and progress watch run over a small level. The test moves the body and holds it at the corner. */
#include "AI/NAV/STALL.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "level/level_nav.h"
#include "ANIM/RAY180.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "PORT/LEVEL_PADS.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { NODES = 4, LINKS = 5, WALK = 1, JUMP_LINK = 8, PLATFORM = 5, JUMP = 0x10, CLIMBING = 0x2000, HOP_FRAMES = 21,
    STALL_LIMIT = 60, WAIT_LIMIT = 1000, SECTORS = 8 };

extern void Nav_SteerAlongRoute(AiController *controller);
extern void Nav_UpdatePlayerSteering(AiController *controller);
extern s32 Nav_RebuildRequestedGoalRoute(void *controller);
extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(void *graph);

CNavData g_navigationGraph;
Shared_World g_world;
CVector3 g_actorRadialDirections[SECTORS] = {{0, 0, 1}, {0.7071f, 0, 0.7071f}, {1, 0, 0}, {0.7071f, 0, -0.7071f},
    {0, 0, -1}, {-0.7071f, 0, -0.7071f}, {-1, 0, 0}, {-0.7071f, 0, 0.7071f}};

static struct { s32 stride, count; NavigationPoint records[NODES]; } points;
static struct { s32 stride, count; NavigationPortal records[LINKS]; } links;
static NavigationSearchNode nodes[NODES];
static LevelActor platform;
static AiController brain;
static SharedPlayer player;
static f32 clear_ground;
static bool wall;
static int air;
static int hops;

/* What the units call outside the route. */
void Nav_SetLinkedActorNodeCosts(void *controller) { (void)controller; }
void Nav_AccumulateNodeTickCosts(void) {}
bool G_LevelPadsFlight(AiController *controller) { return (void)controller, false; }
bool G_LevelPadsApproach(AiController *controller, const NavigationPortal *link)
{
    (void)controller, (void)link;
    return false;
}
void Nav_AddPickupCategoryCosts(void) {}
struct CCollisionInfo2_t g_portalAlternateCollisionQuery, g_portalModeCollisionQuery, g_portalNoModelFlagCollisionQuery,
    g_portalDefaultCollisionQuery;
f32 g_frameElapsedTime = 0.5f, g_portalNodeWaitAndHeightOffset[2] = {15.0f, 61.4399986f};
static bool way_shut;
s32 Insthdr_GetModelCollisionFlag1(void *body) { (void)body; return 0; }
s32 Insthdr_IsInactiveOrCollisionOption4(void *body) { (void)body; return 0; }
s32 Insthdr_GetModelCollisionFlag8(void *body) { (void)body; return 0; }
s32 Unicol_MoveActorWithCollision(LevelActor *body, CVector3 to, u32 *query, f32 step)
{
    (void)body, (void)to, (void)query, (void)step;
    return way_shut;
}
void *InstHdr_GetEnabledItemValue(SharedPlayer *body) { (void)body; return 0; }
f32 Graphu64_ArcCos(f32 value) { return acosf(value); }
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
void Wheel_MeasureWheelReach(SharedPlayer *body, s32 wheel) { ((AiController *)body->aiController)->reach[wheel] = 307.2f; }
void Wheel_MeasureWheelClearance(SharedPlayer *body, s32 wheel)
{
    ((AiController *)body->aiController)->clearance[wheel] = clear_ground;
}

f32 Gobjinst_GetActorRadius(LevelActor *body) { (void)body; return 40.0f; }

/** The arena in play. The test says whether it is one of a pack and where its floor leads to. */
static bool pack_arena, floor_turns;
static const CVector3 corner = {150, 0, 80};
const Level *Level_InPlay(void) { return pack_arena ? (const Level *)&points : 0; }
const MoTechNavMesh *Level_Nav(const Level *level) { (void)level; return 0; }
bool LevelNav_Toward(const MoTechNavMesh *nav, const float from[3], const float to[3], float out[3])
{
    (void)nav, (void)from, (void)to;
    if (!floor_turns) return false;
    out[0] = corner.x, out[1] = corner.y, out[2] = corner.z;
    return true;
}

/** Node 0 leads to node 1 straight through a corner by one kind of link, and round it by nodes 2 and 3. */
static void reset(int kind)
{
    static const CVector3 at[NODES] = {{0, 0, 0}, {400, 0, 0}, {0, 0, 300}, {400, 0, 300}};
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    memset(nodes, 0, sizeof nodes);
    memset(&brain, 0, sizeof brain);
    memset(&player, 0, sizeof player);
    memset(&platform, 0, sizeof platform);
    points.stride = (s32)sizeof points.records[0];
    links.stride = (s32)sizeof links.records[0];
    points.count = NODES;
    links.count = LINKS;
    for (int i = 0; i < NODES; ++i) {
        points.records[i] = (NavigationPoint){at[i], 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < NODES ? &nodes[i + 1] : 0;
        nodes[i].platform = &platform;
        nodes[i].endpoint = (CVector3){5000, 0, 0};
    }
    links.records[0] = (NavigationPortal){2, 0, WALK};
    links.records[1] = (NavigationPortal){0, 1, (u8)kind};
    links.records[2] = (NavigationPortal){0, 2, WALK};
    links.records[3] = (NavigationPortal){2, 3, WALK};
    links.records[4] = (NavigationPortal){3, 1, WALK};
    g_navigationGraph.points = &points;
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavLinks = LINKS;
    g_navigationGraph.nodes = nodes;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
    brain.player = &player;
    player.aiController = &brain;
    brain.mode = brain.goal = 1;
    brain.routeGoal = brain.previousPortalLink = -1;
    for (int i = 0; i < 4; ++i) brain.queue[i] = -1;
    Nav_ResetStall(&brain);
    player.actor.position0 = (CVector3){20, 0, 0};
    player.actor.yaw = 3.14159f;
    clear_ground = 100.0f;
    wall = true;
    air = hops = 0;
}

/** The nearest node to the bot is the one it is at. */
static void find_node(void)
{
    s32 best = 0;
    for (int i = 1; i < NODES; ++i) {
        if (Graphu64_GetPointDistance(&player.actor.position0, &points.records[i]) <
            Graphu64_GetPointDistance(&player.actor.position0, &points.records[best])) best = i;
    }
    if (best != brain.current) {
        brain.previous = brain.current;
        brain.current = best;
    }
}

/** One think frame of a bot that presses jump on every landing, then one step of its body. */
static void frame(bool press)
{
    find_node();
    player.actionFlags = press ? JUMP : 0;
    player.liftInput = player.strafe = player.stick = 0.0f;
    (void)Nav_RebuildRequestedGoalRoute(&brain);
    Nav_SteerAlongRoute(&brain);
    Nav_UpdatePlayerSteering(&brain);
    if (air > 0) {
        --air;
    } else if (((u32)player.actionFlags & (u32)JUMP) != 0u) {
        air = HOP_FRAMES - 1;
        ++hops;
    }
    player.actor.position0.y = air > 0 ? 40.0f : 0.0f;
    if (brain.routeComplete || brain.holdMovement) return;
    const f32 x = brain.destination.x - player.actor.position0.x;
    const f32 z = brain.destination.z - player.actor.position0.z;
    const f32 length = sqrtf(x * x + z * z);
    if (length < 12.0f) return;
    const CVector3 next = {player.actor.position0.x + x / length * 12.0f, player.actor.position0.y,
        player.actor.position0.z + z / length * 12.0f};
    if (wall && next.x > 30.0f && next.x < 300.0f && next.z < 200.0f) return;
    player.actor.position0 = next;
}

static void test_recovers(int kind)
{
    reset(kind);
    for (int i = 0; i < STALL_LIMIT; ++i) frame(true);
    Test_Check(hops >= 2, "the bot hops on the spot first");
    int stalled_at = 0;
    while (!brain.stalled && stalled_at < STALL_LIMIT) {
        frame(true);
        ++stalled_at;
    }
    Test_Check(brain.stalled && brain.stalledFrom == 0 && brain.stalledTo == 1, "the watch finds the stall and its link");
    const int before = hops;
    const CVector3 spot = player.actor.position0;
    while (brain.stalled && stalled_at < 4 * STALL_LIMIT) {
        frame(true);
        ++stalled_at;
        Test_Check(!brain.stalled || hops == before, "the bot holds its jumps until it has moved");
    }
    Test_Check(!brain.stalled && fabsf(player.actor.position0.z - spot.z) > 90.0f, "the bot leaves the spot");
    bool around = false;
    int frames = 0;
    for (; frames < 300 && brain.current != 1; ++frames) {
        frame(false);
        around = around || brain.current == 3;
    }
    Test_Check(brain.current == 1 && around, "the bot reaches its goal by the other way");
}

static void test_shut_in(void)
{
    reset(WALK);
    clear_ground = 0.0f;
    for (int i = 0; i < 2 * STALL_LIMIT; ++i) frame(true);
    Test_Check(brain.stalled, "a bot with no clear side is stalled");
    Test_Check(brain.destination.x == 0.0f && brain.destination.z == 0.0f, "it steps back to the node it came from");
    const int before = hops;
    for (int i = 0; i < 2 * STALL_LIMIT; ++i) {
        player.actor.position0 = (CVector3){20, 0, 0};
        frame(true);
    }
    Test_Check(brain.stallAttempts > 1, "it tries again");
    Test_Check(hops - before <= 4, "it no longer hops on every landing");
}

static void test_new_goal(void)
{
    reset(WALK);
    brain.stallAttempts = 1;
    brain.stallAvoidFrames = 200;
    for (int i = 0; i < 4 * STALL_LIMIT && brain.stallAttempts < 2; ++i) {
        player.actor.position0 = (CVector3){20, 0, 0};
        Nav_SteerAlongRoute(&brain);
    }
    Test_Check(brain.goal == brain.current && brain.mode == brain.current, "a second stall frees the bot to pick a goal");
}

static void test_leaves_alone(void)
{
    reset(WALK);
    wall = false;
    for (int i = 0; i < 100 && brain.current != 1; ++i) frame(true);
    Test_Check(brain.current == 1 && hops > 0 && brain.stallAttempts == 0, "a bot that gets on keeps its jumps");
    for (int i = 0; i < 4 * STALL_LIMIT; ++i) frame(false);
    Test_Check(brain.stallAttempts == 0, "a bot at its goal may stand");

    reset(PLATFORM);
    player.actor.position0 = (CVector3){0, 0, 0};
    for (int i = 0; i < 4 * STALL_LIMIT; ++i) frame(false);
    Test_Check(brain.holdMovement && brain.stallAttempts == 0, "a bot may wait for a platform");
    for (int i = 0; i < WAIT_LIMIT && brain.stallAttempts == 0; ++i) frame(false);
    Test_Check(brain.stallAttempts == 1 && brain.stallAvoidFrames > 0 && brain.stalledFrom == 0 && brain.stalledTo == 1,
               "but not for one that never comes, and then it goes round that link");

    reset(WALK);
    player.jumpCooldown = 1.0f;
    for (int i = 0; i < 4 * STALL_LIMIT; ++i) frame(false);
    Test_Check(brain.stallAttempts == 0, "a stunned bot may stand");

    reset(WALK);
    player.actor.motionState = CLIMBING;
    for (int i = 0; i < 4 * STALL_LIMIT; ++i) {
        player.actor.position0 = (CVector3){0, 5.0f * (f32)i, 0};
        Nav_WatchRouteProgress(&brain);
    }
    Test_Check(brain.stallAttempts == 0, "a climb is progress");
}

/** A bot on the lower floor whose point is on the upper one. */
static void test_fell(void)
{
    enum { UP = 0, UP_NEXT = 1, DOWN = 2, GROUND = 4 };
    for (int kind = 0; kind < 7; ++kind) {
        reset(WALK);
        points.records[UP].position.y = points.records[UP_NEXT].position.y = 300.0f;
        player.actor.position0 = (CVector3){10, 0, 200};
        player.actor.motionState = GROUND;
        brain.current = UP;
        brain.previous = kind >= 5 ? DOWN : UP_NEXT;
        brain.queue[0] = UP_NEXT;
        brain.routeGoal = UP_NEXT;
        way_shut = kind == 1;
        if (kind == 2) player.actor.motionState = 0;
        if (kind == 3) brain.linkTraversalPhase = 3;
        if (kind == 4) player.actor.position0.y = 200.0f;
        if (kind == 6) links.records[0].kind = links.records[2].kind = JUMP_LINK;
        Nav_RejoinGraph(&brain);
        const bool joins = kind == 0 || kind == 6;
        Test_Check(brain.current == (joins ? DOWN : UP) && (brain.queue[0] == -1) == joins && (brain.routeGoal == -1) == joins,
                   "only a bot that stands on another floor with a free way to a point there takes that point, and one on "
                   "the slope between the two keeps his route");
    }
    way_shut = false;
}

/** A bot at the bottom of a pool. Its point lies on the bank far over it, or on the surface of the water. */
static void test_sank(void)
{
    enum { BANK = 0, SURFACE = 3, SWIMMING = 0x1000, ON_SURFACE = 0x100000 };
    for (int kind = 0; kind < 4; ++kind) {
        reset(WALK);
        for (int i = 0; i < NODES; ++i) points.records[i].position.y = 600.0f;
        if (kind != 3) points.records[SURFACE] = (NavigationPoint){points.records[SURFACE].position, ON_SURFACE};
        player.actor.position0 = (CVector3){10, 0, 0};
        player.actor.motionState = SWIMMING;
        brain.current = kind == 1 ? SURFACE : BANK;
        way_shut = kind == 2;
        const s32 before = brain.current;
        Nav_RejoinGraph(&brain);
        Test_Check(brain.current == (kind == 0 ? SURFACE : before), "only a swimmer far under a point on land takes the free point in the water");
    }
    way_shut = false;
}

/** A bot at the top of a drop aims past the point it drops to while the edge holds it, and at that point once it falls. */
static void test_drops(void)
{
    enum { FALL_LINK = 3, GROUND = 4 };
    for (int kind = 0; kind < 4; ++kind) {
        reset(kind == 2 ? WALK : FALL_LINK);
        points.records[0].position.y = kind == 3 ? 30.0f : 600.0f;
        player.actor.position0 = (CVector3){385, points.records[0].position.y, 0};
        player.actor.motionState = kind == 1 ? 0 : GROUND;
        brain.current = brain.previous = 0;
        brain.queue[0] = 1;
        Nav_SteerAlongRoute(&brain);
        Test_Check(brain.destination.x == (kind == 0 ? 500.0f : 400.0f) && brain.destination.z == 0.0f,
                   "only a bot that stands high over the end of a drop goes on past it");
    }
}

/** A bot that walks goes round the corner of the floor of a pack arena. In the air, on a drop, on a cartridge level and where the floor
 * leads straight on he heads for his point. */
static void test_keeps_to_the_floor(void)
{
    enum { FALL_LINK = 3, GROUND = 4 };
    for (int kind = 0; kind < 5; ++kind) {
        reset(kind == 1 ? FALL_LINK : WALK);
        player.actor.motionState = kind == 2 ? 0 : GROUND;
        pack_arena = kind != 3;
        floor_turns = kind != 4;
        brain.current = brain.previous = 0;
        brain.queue[0] = 1;
        Nav_SteerAlongRoute(&brain);
        const CVector3 *wanted = kind == 0 ? &corner : &points.records[1].position;
        Test_Check(brain.destination.x == wanted->x && brain.destination.z == wanted->z, "only a bot that walks on a turning floor heads for its corner");
    }
    pack_arena = floor_turns = false;
}

/** A deck of 150 units halts over a fighter up to 95 from its middle. A bot of a pack arena that comes to its waiting point from under
 * it goes on to that point, and one that is clear of it stands. On a cartridge level it stands where it came near. */
static void test_waits_beside_the_deck(void)
{
    static struct { ActorDefinitionFlagsView header; char shape[sizeof(CollisionShapeDefinition)]; } definition;
    CollisionShapeDefinition *deck = (CollisionShapeDefinition *)&definition.header.flags;
    deck->kind = 2;
    deck->halfWidth = deck->halfDepth = 150.0f;
    for (int kind = 0; kind < 3; ++kind) {
        reset(PLATFORM);
        platform.definition = (void *)&definition;
        platform.position0 = (CVector3){0, 900, 0};
        nodes[0].endpoint = (CVector3){kind == 1 ? 130.0f : 80.0f, 0, 0};
        pack_arena = kind != 2;
        brain.current = brain.previous = 0;
        brain.queue[0] = 1;
        Nav_SteerAlongRoute(&brain);
        const bool leaves = brain.holdMovement == 0 && brain.destination.x == 0.0f;
        Test_Check(leaves == (kind == 0) && (leaves || brain.holdMovement == 1), "a bot waits for a lift beside its deck and not under it");
    }
    pack_arena = false;
}

int main(void)
{
    test_waits_beside_the_deck();
    test_keeps_to_the_floor();
    test_fell();
    test_drops();
    test_sank();
    test_recovers(WALK);
    test_recovers(JUMP_LINK);
    test_shut_in();
    test_new_goal();
    test_leaves_alone();
    puts("bot_stall: ok");
    return 0;
}
