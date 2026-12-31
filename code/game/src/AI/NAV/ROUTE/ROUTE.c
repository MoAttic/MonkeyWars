#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "AI/ROUTE_RELATION_GRID.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "TYPES.H"
#include <stddef.h>
#include "AI/NAV/ROUTE/ROUTE.H"

extern void Portal_ResetSearchState(void *graph);

extern void Route_ClearGoalList(void *);

extern void Nav_AddGoalNode(void *, s32);

extern void Route_SearchPathByKey(void *graph, s32 startKey);

extern void Portal_SearchPath(void *graph, void *node);

void Route_SearchSingleGoalPath(void *graph, s32 startKey, s32 goalKey) {
    Portal_ResetSearchState(graph);
    Route_ClearGoalList(graph);
    Nav_AddGoalNode(graph, goalKey);
    Route_SearchPathByKey(graph, startKey);
}

/** Find a keyed node in the object's list and pass it to Portal_SearchPath. */
void Route_SearchPathByKey(void *graph, s32 key) {
    NavigationSearchNode *node = ((NavigationSearchNode *)(((CNavData *)graph)->nodes));
#line 28

    if (node == 0) {
        goto not_found;
    }
loop:
    if (node->key == key) {
        goto found;
    }
    node = ((NavigationSearchNode *)(node->next));
#line 37
    if (node != 0) {
        goto loop;
    }
not_found:
    node = 0;
found:
    Portal_SearchPath(graph, node);
}

/** Write the first count nodes of the route the last search found, nearest first and without the start node. A search
 * that started on its goal gives that one node. A search that reached no goal leaves every entry at -1. */
void Route_ReconstructSearchPath(void *cNavData, s32 *output, s32 count) {
    const CNavData *graph = cNavData;
    const NavigationSearchNode *node = graph->nodes;
    s32 i;

    if (count <= 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        output[i] = -1;
    }
    while (node != 0 && node->key != graph->result) {
        node = node->next;
    }
    if (node == 0) {
        return;
    }
    if (node->parent == 0) {
        output[0] = node->key;
        return;
    }
    for (; node->parent != 0; node = node->parent) {
        for (i = count - 1; i > 0; i--) {
            output[i] = output[i - 1];
        }
        output[0] = node->key;
    }
}

static bool Route_HasNode(const CNavData *table, s32 node) {
    return node >= 0 && node < table->m_nNavNodes;
}

/* A node the level lacks, such as the -1 of a bot that has none yet, has no route to or from it. */
s32 Route_GetRouteRelation(void *relationTable, s32 sourceNode, s32 destinationNode) {
    CNavData *table = relationTable;
    RouteRelationBytes *bytes;
    ptrdiff_t index;

    if (!Route_HasNode(table, sourceNode) || !Route_HasNode(table, destinationNode)) {
        return 0;
    }
    bytes = (RouteRelationBytes *)table->links;
    index = ((ptrdiff_t)sourceNode * table->m_nNavNodes + destinationNode) * bytes->stride;
    return bytes->entries[index];
}

void Route_ClearGoalList(void *cNavData) {
    CNavData *graph = (CNavData *)cNavData;
    s32 i;
    s32 value = -1;
    for (i = 63; i >= 0; i--) {
        graph->m_nGoalList[i] = value;
    }
}
