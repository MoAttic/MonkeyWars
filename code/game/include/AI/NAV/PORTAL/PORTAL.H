#ifndef AI_NAV_PORTAL_PORTAL_H
#define AI_NAV_PORTAL_PORTAL_H
#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"

void Portal_AssignPlatformEndpoints(CNavData *graph);
f32 Portal_GetEngagementDistance(AiController *controller);
void Portal_UpdateActorCurrentNode(CNavData *graph, SharedPlayer *actor, f32 frameStep);
#endif
