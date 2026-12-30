#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "include_asm.h"
#include "AI/NAV/PATROL/PATROL.H"

/* Runs a computer player's patrol step: starts its route at 0x224 on the first route of g_world_AchieveUpdateresultsscreen,
   or random roaming (-2) when there are none; once within g_patrolGoalArrivalDistance of its goal node it advances the
   route position at 0x228 (wrapping at the route length) and drops the goal; a dropped goal is then
   taken from the route through Scene_GetPlatformRoutePoint and Portal_FindNearestPointIndex_Patrol, or a random node of g_navigationGraph when
   roaming; finally runs Nav_SteerAlongRoute, Nav_RunBehaviorHandler and Nav_UpdatePlayerSteering. */

extern Clip *Scene_GetPlatformRoute(Shared_World *set, s32 route);
extern void *Scene_GetPlatformRoutePoint(Shared_World *set, s32 route, s32 pos);
extern s32 Portal_FindNearestPointIndex(CNavData *list, void *id);
extern void *Portal_GetGraphPoint(CNavData *list, s32 index);
extern void *Scaled_GetControllerPosition(AiController *bot);
extern f32 Graphu64_GetPointDistance(void *a, void *b);
extern void Nav_SteerAlongRoute(AiController *bot);
extern void Nav_RunBehaviorHandler(AiController *bot);
extern void Nav_UpdatePlayerSteering(AiController *bot);

void Nav_UpdatePatrolRoute(struct SharedPlayer *sharedPlayer)
{
    LevelActor *actor = (LevelActor *)sharedPlayer;
    AiController *bot = ((AiController *)(((SharedPlayer *)(actor->behavior.animation))->aiController));
#line 44
    CNavData *nodes = &g_navigationGraph;
    void *pos;
    Clip *route;

    if (bot->patrolRoute == -1) {
        Shared_World *routes = &g_world;

        if (*((s32 *)(routes->routeCount)) > 0) {
#line 52
            bot->patrolRoute = 0;
            bot->patrolRoutePosition = 0;
            Scene_GetPlatformRoute(routes, bot->patrolRoute);
        } else {
            bot->patrolRoute = -2;
            bot->patrolRoutePosition = -1;
        }
        bot->mode = -1;
    }
    if (bot->current == bot->mode && bot->mode != -1) {
        pos = Scaled_GetControllerPosition(bot);
        if (Graphu64_GetPointDistance(pos, Portal_GetGraphPoint(nodes, bot->mode)) < g_patrolGoalArrivalDistance) {
            if (bot->patrolRoute >= 0) {
                route = Scene_GetPlatformRoute(&g_world, bot->patrolRoute);
                bot->patrolRoutePosition++;
                /* Past the end too: a route of no points must not let the position grow. */
                if (bot->patrolRoutePosition >= route->frames) {
                    bot->patrolRoutePosition = 0;
                }
            }
            bot->mode = -1;
        }
    }
    /* A level without navigation nodes has none to head for. */
    if (bot->mode == -1 && nodes->m_nNavNodes > 0) {
        if (bot->patrolRoute == -2) {
            bot->mode = Graphu64_NextRandom() % nodes->m_nNavNodes;
        } else {
            bot->mode = Portal_FindNearestPointIndex(nodes, Scene_GetPlatformRoutePoint(&g_world, bot->patrolRoute, bot->patrolRoutePosition));
        }
    }
    Nav_SteerAlongRoute(bot);
    Nav_RunBehaviorHandler(bot);
    Nav_UpdatePlayerSteering(bot);
}


/* Reset the two bot state words reached through the actor and player records. */
void Nav_ResetPatrolRouteSelection(struct SharedPlayer *object) {
    LevelActor *actor = (LevelActor *)object;
    AiController *bot = ((AiController *)(((SharedPlayer *)(actor->behavior.animation))->aiController));
#line 92
    bot->handlerIndex = 0;
    bot->patrolRoute = -1;
}
