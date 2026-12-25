/* Temporary probe, never committed. */
#include "COMMON/ACTORREC.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WORLD.H"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CNavData g_navigationGraph;
Shared_World g_world;
CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult *g_collisionCurrentActor;
float g_portalEstimateEmptyDistance = -1.0f, g_portalExitEstimateEmptyDistance = -1.0f;
float g_portalSearchEmptyTotal = -1.0f, g_portalSearchInitialMinimum = -1.0f, g_portalFlaggedNodeCost = 51200.0f;
float g_portalResetSearchValue = -1.0f, g_portalRelatedGoalDefaultValue = -1.0f;
float g_portalFirstGoalEmptyDistance = 1e9f, g_portalRelatedGoalEmptyDistance = 1e7f;
float g_linkedActorNodeDefaultCost = 51200.0f, g_navigationNodeTickCostScale = 10.24f;
float g_pickupCategoryNodeCost = -614.4f, g_patrolGoalArrivalDistance = 102.4f;
float g_ballisticInverseDistanceScale = 1.0f, g_ballisticArcSampleRate = 4.0f / 3.0f;
float g_ballisticAccelerationScale = 0.5f;

void Route_SearchSingleGoalPath(void *, s32, s32);
void Route_ReconstructSearchPath(void *, s32 *, s32);
void Portal_ResetSearchState(CNavData *);
void Route_ClearGoalList(void *);
void Nav_SelectFlaggedRoamingGoal(void *);
void Nav_ChooseNewRoamingGoal(void *);
void Nav_UpdatePatrolRoute(SharedPlayer *);
void Nav_SetLinkedActorNodeCosts(char *);
s32 Nav_IsBallisticArcObstructed(AiController *, f32, f32);

static unsigned seed = 1;
s32 Graphu64_NextRandom(void) { seed = seed * 1103515245u + 12345u; return (s32)(seed / 65536u % 32768u); }
void Graphu64_SubtractVectors(CVector3 *o, CVector3 *a, CVector3 *b) { *o = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z}; }
f32 Graphu64_GetSquaredDistance(void *l, void *r) { CVector3 d; Graphu64_SubtractVectors(&d, l, r); return d.x * d.x + d.y * d.y + d.z * d.z; }
f32 Graphu64_GetPointDistance(void *l, void *r) { return sqrtf(Graphu64_GetSquaredDistance(l, r)); }
static int sweeps, sweepHit;
s32 CCollision_SweepPoint(InstanceHdr *a, CVector3 c, CVector3 d, void *i) { (void)a, (void)c, (void)d, (void)i; ++sweeps; return sweepHit; }
s32 Defs_FindSortedGroupRange(u32 *k, s32 n, u32 g, s32 *f, s32 *l) { (void)k, (void)n, (void)g, (void)f, (void)l; return 0; }
void *GetPackSection(void *t, s32 i) { (void)i; return t; }
f32 Rumble_SamplePackedFloatRange(s32 p) { return (f32)p; }
Clip *Scene_GetPlatformRoute(Shared_World *w, s32 r) { (void)w, (void)r; return 0; }
void *Scene_GetPlatformRoutePoint(Shared_World *w, s32 r, s32 p) { (void)w, (void)r, (void)p; return 0; }
void *Scaled_GetControllerPosition(AiController *b) { return &((SharedPlayer *)b->player)->actor.position0; }
void Nav_SteerAlongRoute(AiController *b) { (void)b; }
void Nav_RunBehaviorHandler(AiController *b) { (void)b; }
void Nav_UpdatePlayerSteering(AiController *b) { (void)b; }
void Scaled_ResetBehaviorState(void *b) { (void)b; }
void Nav_SetPickupGoalWeights(void *b) { (void)b; }

static struct { s32 stride, count; NavigationPoint records[40]; } points;
static struct { s32 stride, count; NavigationPortal records[80]; } links;
static NavigationSearchNode nodes[40];
static void add_link(int a, int b) { links.records[links.count++] = (NavigationPortal){(u16)a, (u16)b, 1}; g_navigationGraph.m_nNavLinks = links.count; }
static void build(int n, int line) {
    points.stride = (s32)sizeof points.records[0];
    links.stride = (s32)sizeof links.records[0];
    for (int i = 0; i < n; ++i) {
        points.records[i] = (NavigationPoint){{100.0f * (float)i, 0.0f, 0.0f}, 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < n ? &nodes[i + 1] : 0;
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavNodes = n;
    g_navigationGraph.nodes = n ? nodes : 0;
    for (int i = 1; line && i < n; ++i) add_link(i - 1, i);
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
}

int main(int argc, char **argv) {
    int c = argc > 1 ? atoi(argv[1]) : 0;
    static SharedPlayer walker, other;
    static AiController bot, otherBot;
    s32 route[4];
    walker.aiController = &bot;
    walker.actor.behavior.animation = &walker;
    bot.player = &walker;
    if (c == 1) {
        build(33, 1);
        for (int i = 0; i < 33; ++i) points.records[i].attributes = 0x08000000u;
        Nav_SelectFlaggedRoamingGoal(&bot);
    } else if (c == 2) {
        build(8, 1);
        for (int i = 0; i < 8; ++i) points.records[i].attributes = i == 5 ? 0u : 0x04000000u;
        bot.goal = 5;
        Nav_SelectFlaggedRoamingGoal(&bot);
        printf("goal=%d mode=%d\n", bot.goal, bot.mode);
    } else if (c == 3) {
        build(2, 0);
        for (int i = 0; i < 65; ++i) add_link(0, 1);
        Route_SearchSingleGoalPath(&g_navigationGraph, 0, 1);
    } else if (c == 4) {
        build(3, 1);
        add_link(1, 1);
        Route_SearchSingleGoalPath(&g_navigationGraph, 0, 2);
        printf("result=%d parent_is_self=%d\n", g_navigationGraph.result, nodes[1].parent == &nodes[1]);
        fflush(stdout);
        Route_ReconstructSearchPath(&g_navigationGraph, route, 4);
        puts("returned");
    } else if (c == 5) {
        build(3, 0);
        add_link(0, 1);
        points.records[1].position.x = NAN;
        Route_SearchSingleGoalPath(&g_navigationGraph, 0, 2);
        puts("returned");
    } else if (c == 6) {
        build(1, 0);
        Nav_ChooseNewRoamingGoal(&bot);
        printf("nodes=1 goal=%d mode=%d\n", bot.goal, bot.mode);
    } else if (c == 7) {
        build(0, 0);
        bot.patrolRoute = -2;
        bot.mode = -1;
        Nav_UpdatePatrolRoute(&walker);
    } else if (c == 8) {
        static CollisionResult swept;
        g_collisionCurrentActor = &swept;
        bot.distance = 100.0f;
        bot.targetPosition = (CVector3){100.0f, 0.0f, 0.0f};
        bot.targetPitch = 30.0f;
        sweepHit = 1;
        int blocked = Nav_IsBallisticArcObstructed(&bot, 100.0f, -10.0f);
        printf("pitch 30 deg, blocked world: obstructed=%d sweeps=%d\n", blocked, sweeps);
        sweeps = sweepHit = 0;
        bot.targetPitch = 0.0f;
        bot.distance = 0.001f;
        Nav_IsBallisticArcObstructed(&bot, 100.0f, -10.0f);
        printf("distance 0.001 speed 100: sweeps=%d\n", sweeps);
    } else if (c == 9) {
        build(3, 1);
        other.aiController = &otherBot;
        other.actor.behavior.animation = &other;
        otherBot.current = -1;
        bot.candidates[0] = &other.actor;
        Nav_SetLinkedActorNodeCosts((char *)&bot);
    } else if (c == 10) {
        build(3, 1);
        add_link(0, 3);
        Route_SearchSingleGoalPath(&g_navigationGraph, 0, 2);
    }
    return 0;
}
