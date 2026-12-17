#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ROUTE_CHASE_RECORDS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "include_asm.h"

/* Runs a computer player's patrol step: starts its route at 0x224 on the first route of g_world_AchieveUpdateresultsscreen,
   or random roaming (-2) when there are none; once within g_patrolGoalArrivalDistance of its goal node it advances the
   route position at 0x228 (wrapping at the route length) and drops the goal; a dropped goal is then
   taken from the route through Scene_GetPlatformRoutePoint and Portal_FindNearestPointIndex_Patrol, or a random node of g_navigationGraph when
   roaming; finally runs Nav_SteerAlongRoute, Nav_RunBehaviorHandler and Nav_UpdatePlayerSteering. */













extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, RoutePatrolNodes)



extern Clip *Scene_GetPlatformRoute(PatrolRouteSet *set, s32 route);
extern void *Scene_GetPlatformRoutePoint(PatrolRouteSet *set, s32 route, s32 pos);
extern s32 Portal_FindNearestPointIndex(RoutePatrolNodes *list, void *id);
extern void *Portal_GetGraphPoint(RoutePatrolNodes *list, s32 index);
extern void *Scaled_GetControllerPosition(PatrolBot *bot);
extern f32 Graphu64_GetPointDistance(void *a, void *b);
extern void Nav_SteerAlongRoute(PatrolBot *bot);
extern void Nav_RunBehaviorHandler(PatrolBot *bot);
extern void Nav_UpdatePlayerSteering(PatrolBot *bot);

void Nav_UpdatePatrolRoute(PatrolActor *actor)
{
#if __SIZEOF_POINTER__ > 4
    PatrolBot *bot = GUEST_GET(GUEST_GET(actor->player, PatrolPlayer *)->bot, PatrolBot *);
#else
#line 43
    PatrolBot *bot = actor->player->bot;
#endif
#line 44
    RoutePatrolNodes *nodes = &g_navigationGraph;
    void *pos;
    Clip *route;

    if (bot->route == -1) {
        Shared_World *routes = &g_world;

#if __SIZEOF_POINTER__ > 4
        if (*GUEST_GET(routes->routeCount, s32 *) > 0) {
#else
#line 51
        if (*routes->routeCount > 0) {
#endif
#line 52
            bot->route = 0;
            bot->routePos = 0;
            Scene_GetPlatformRoute(routes, bot->route);
        } else {
            bot->route = -2;
            bot->routePos = -1;
        }
        bot->goal = -1;
    }
    if (bot->node == bot->goal) {
        pos = Scaled_GetControllerPosition(bot);
        if (Graphu64_GetPointDistance(pos, Portal_GetGraphPoint(nodes, bot->goal)) < g_patrolGoalArrivalDistance) {
            if (bot->route >= 0) {
                route = Scene_GetPlatformRoute(&g_world, bot->route);
                bot->routePos++;
                if (bot->routePos == route->frames) {
                    bot->routePos = 0;
                }
            }
            bot->goal = -1;
        }
    }
    if (bot->goal == -1) {
        if (bot->route == -2) {
            bot->goal = Graphu64_NextRandom() % nodes->count;
        } else {
            bot->goal = Portal_FindNearestPointIndex(nodes, Scene_GetPlatformRoutePoint(&g_world, bot->route, bot->routePos));
        }
    }
    Nav_SteerAlongRoute(bot);
    Nav_RunBehaviorHandler(bot);
    Nav_UpdatePlayerSteering(bot);
}


#if !(defined(VERSION_DE))
/* Reset the two bot state words reached through the actor and player records. */
void Nav_ResetPatrolRouteSelection(void *object) {
    RouteChaseActor *actor = object;
#if __SIZEOF_POINTER__ > 4
    RouteChaseBot *bot = GUEST_GET(GUEST_GET(actor->player, PatrolPlayer *)->bot, RouteChaseBot *);
#else
#line 91
    RouteChaseBot *bot = actor->player->bot;
#endif
#line 92
    bot->resetWord220 = 0;
    bot->resetWord224 = -1;
}
#endif

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU)
unsigned int func_80212FBC_de_padding_13BF4[3] = {
    0x4600B306, 0x4600B03C, 0x00000000,
};
#endif
#if defined(VERSION_EU_X)
unsigned int func_80212FBC_de_padding_13BF4[3] = {
    0xA2220035, 0x822300CA, 0x10650004,
};
#endif
#endif
