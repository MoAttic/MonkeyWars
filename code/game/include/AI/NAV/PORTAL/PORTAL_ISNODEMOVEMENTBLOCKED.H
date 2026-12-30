#ifndef AI_NAV_PORTAL_PORTAL_ISNODEMOVEMENTBLOCKED_H
#define AI_NAV_PORTAL_PORTAL_ISNODEMOVEMENTBLOCKED_H
#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/ITEMRECAT20V1.H"

int Portal_FindLinkIndex(CNavData *graph, int from, int to);
void *Portal_GetStridedTableEntry(CNavData *graph, int index);
s32 Portal_IsNodeMovementBlocked(s32 **nodeStorage, ActorInstanceHeader *instance, s32 nodeKey);
s32 Portal_IsReversibleLink(Link *link);
s32 Portal_FindNearestPointIndex(CNavData *pointSet, void *point);
void *Portal_FindSearchNode(char *object, s32 current);
void *Portal_GetGraphPoint(void *table, int index);
void Portal_ResetSearchState(CNavData *graph);
#endif
