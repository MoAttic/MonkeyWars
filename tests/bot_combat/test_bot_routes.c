/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A bot presses jump on a jump link, walks to the node its pickup route added, takes only idle objects as goals, and steers
 * straight to its goal while it is on no node. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern CNavData g_navigationGraph;
extern void Nav_SteerAlongRoute(AiController *controller);
extern void Nav_UpdatePlayerSteering(AiController *controller);
extern void Nav_UpdateTargetSteering(AiController *controller);
extern s32 Nav_ComputeScaledPointCentroid(AiController *controller);
extern s32 Nav_AddInactiveObjectGoals(void);
extern void Route_ClearGoalList(void *graph);

enum { NODES = 4, LINKS = 2, JUMP_LINK = 1, KIND_JUMP = 8, JUMP = 0x10, PRESS_JUMP = 5, OBJECT = 1614, WITH_OBJECT = 0x10000 + OBJECT };

static struct { s32 stride, count; NavigationPoint records[NODES]; } points;
static struct { s32 stride, count; NavigationPortal records[LINKS]; } links;
static NavigationSearchNode nodes[NODES];
static AiController brain;
static SharedPlayer player;

/** Lays four nodes 100 apart with a jump link from the first to the second. */
static void reset(void)
{
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    memset(nodes, 0, sizeof nodes);
    memset(&brain, 0, sizeof brain);
    memset(&player, 0, sizeof player);
    points.stride = (s32)sizeof points.records[0];
    links.stride = (s32)sizeof links.records[0];
    points.count = NODES;
    links.count = LINKS;
    for (int i = 0; i < NODES; ++i) {
        points.records[i] = (NavigationPoint){{100.0f * (f32)i, 0.0f, 0.0f}, 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < NODES ? &nodes[i + 1] : 0;
    }
    links.records[0] = (NavigationPortal){2, 3, 1};
    links.records[JUMP_LINK] = (NavigationPortal){0, 1, KIND_JUMP};
    g_navigationGraph.points = &points;
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavLinks = LINKS;
    g_navigationGraph.nodes = nodes;
    Route_ClearGoalList(&g_navigationGraph);
    brain.player = &player;
    player.aiController = &brain;
}

/** The jump is one link of the level, the first of all or a later one. */
static void test_jump(int jump)
{
    reset();
    links.records[JUMP_LINK - jump] = (NavigationPortal){2, 3, 1};
    links.records[jump] = (NavigationPortal){0, 1, KIND_JUMP};
    brain.mode = brain.queue[0] = 1;
    brain.queue[1] = brain.queue[2] = brain.queue[3] = -1;
    brain.previousPortalLink = jump;
    brain.linkTraversalPhase = PRESS_JUMP;
    Nav_SteerAlongRoute(&brain);
    Test_Check(brain.linkTraversalPhase == PRESS_JUMP + 1, "the jump step of the link ran");
    Test_Check(player.actionFlags == JUMP, "the bot presses jump");
    Test_Check(player.inputFlags == 0, "it holds no button for it");
}

static void test_pickup_point(void)
{
    reset();
    brain.candidateCount = 1;
    brain.stageDirections[0] = (CVector3){0.0f, 0.0f, 1.0f};
    brain.word1C0 = 0;
    brain.word1C4 = 2;
    nodes[0].wait = 7.0f;
    nodes[2].wait = 50.0f;
    Test_Check(Nav_ComputeScaledPointCentroid(&brain) == 1, "the route stage is done");
    Test_Check(fabsf(brain.home.x - 200.0f) < 0.01f && fabsf(brain.home.z - 50.0f) < 0.01f,
               "the bot walks to the node the route added, by that node's own distance");
}

static void test_object_goals(void)
{
    static LevelActor idle, used;
    reset();
    idle.behavior.flags = 1;
    used.behavior.state = 2;
    points.records[1].attributes = points.records[3].attributes = WITH_OBJECT;
    nodes[1].object = &idle;
    nodes[3].object = &used;
    Test_Check(Nav_AddInactiveObjectGoals() == 1, "one object waits to be used");
    Test_Check(nodes[1].goal == 1 && nodes[3].goal == 0, "the idle one is the goal");
}

/** Whatever stands in memory before the points of the level is no place to walk from. */
static void test_no_node(void (*steer)(AiController *))
{
    static struct { u32 before[2]; s32 stride, count; NavigationPoint records[1]; } level;
    reset();
    level.before[0] = level.before[1] = 0xFFFFFF00u; /* not a number */
    level.stride = (s32)sizeof level.records[0];
    level.count = 1;
    g_navigationGraph.points = &level.stride;
    brain.current = -1;
    player.actor.position0 = (CVector3){30.0f, 0.0f, -20.0f};
    brain.destination = (CVector3){330.0f, 0.0f, 380.0f};
    steer(&brain);
    Test_Check(fabsf(player.strafe) <= 1.0f && fabsf(player.liftInput) <= 1.0f, "a bot on no node steers by numbers");
    Test_Check(hypotf(player.strafe, player.liftInput) > 0.5f || fabsf(player.stick) > 0.0f, "it is on its way");
}

int main(void)
{
    test_jump(0);
    test_jump(JUMP_LINK);
    test_pickup_point();
    test_object_goals();
    test_no_node(Nav_UpdatePlayerSteering);
    test_no_node(Nav_UpdateTargetSteering);
    puts("bot_routes: ok");
    return 0;
}
