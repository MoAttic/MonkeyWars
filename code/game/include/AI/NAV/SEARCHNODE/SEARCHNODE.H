#ifndef AI_NAV_SEARCHNODE_SEARCHNODE_H
#define AI_NAV_SEARCHNODE_SEARCHNODE_H
#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"

void Nav_AddGoalNode(CNavData *graph, int id);
s32 Nav_HasOpenSearchNodes(CNavData *cNavData);
#endif
