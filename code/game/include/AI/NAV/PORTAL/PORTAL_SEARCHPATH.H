#ifndef AI_NAV_PORTAL_PORTAL_SEARCHPATH_H
#define AI_NAV_PORTAL_PORTAL_SEARCHPATH_H
#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"

s32 Portal_CollectDirectedNeighbors(CNavData *graph, s32 nodeKey, s32 preferredNodeKey, s32 *neighborsOut, s32 reverseDirection);
s32 Portal_FindPortalRoute(CNavData *graph, s32 startNode, u8 portalKind, s32 maxDepth);
s32 Portal_SearchRelatedGoalPath(CNavData *obj, s32 key, s32 requested, void *owner);
#endif
