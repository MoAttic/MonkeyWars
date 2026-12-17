#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "AI/ROUTE_RELATION_GRID.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "TYPES.H"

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
#if __SIZEOF_POINTER__ > 4
    NavigationSearchNode *node = GUEST_GET(((CNavData *)graph)->nodes, NavigationSearchNode *);
#else
#line 27
    NavigationSearchNode *node = ((CNavData *)graph)->nodes;
#endif
#line 28

    if (node == 0) {
        goto not_found;
    }
loop:
    if (node->key == key) {
        goto found;
    }
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(node->next, NavigationSearchNode *);
#else
#line 36
    node = node->next;
#endif
#line 37
    if (node != 0) {
        goto loop;
    }
not_found:
    node = 0;
found:
    Portal_SearchPath(graph, node);
}

void Route_ReconstructSearchPath(char *owner, s32 *output, s32 count) {
    s32 i;
    s32 done;
    s32 value;
    NavigationSearchNode *node;

    for (i = 0; i < count; i++) {
        output[i] = -1;
    }

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((CNavData *)owner)->nodes, NavigationSearchNode *);
#else
#line 56
    node = ((CNavData *)owner)->nodes;
#endif
#line 57
    value = ((CNavData *)owner)->result;
    done = 0;
    if (node == 0) {
        goto not_found;
    }
    do {
        if (node->key == value) {
            owner = (char *)node;
            goto found;
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, NavigationSearchNode *);
#else
#line 67
        node = node->next;
#endif
#line 68
    } while (node != 0);
not_found:
    owner = 0;
found:
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(((NavigationSearchNode *)owner)->parent)== 0) {
#else
#line 72
    if (((NavigationSearchNode *)owner)->parent == 0) {
#endif
#line 73
        output[0] = ((NavigationSearchNode *)owner)->key;
        return;
    }

    while (done == 0) {
        for (i = count - 1; i > 0; i--) {
            output[i] = output[i - 1];
        }
        output[0] = ((NavigationSearchNode *)owner)->key;
#if __SIZEOF_POINTER__ > 4
        owner = GUEST_GET(((NavigationSearchNode *)owner)->parent, char *);
#else
#line 82
        owner = (char *)((NavigationSearchNode *)owner)->parent;
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(((NavigationSearchNode *)owner)->parent)== 0) {
#else
#line 83
        if (((NavigationSearchNode *)owner)->parent == 0) {
#endif
#line 84
            done = 1;
        }
    }
}

s32 Route_GetRouteRelation(void *relationTable, s32 sourceNode, s32 destinationNode) {
    RouteRelationTableView *table = relationTable;
#if __SIZEOF_POINTER__ > 4
    RouteRelationBytes *bytes = GUEST_GET(table->relationBytes, RouteRelationBytes *);
#else
#line 91
    RouteRelationBytes *bytes = (RouteRelationBytes *)table->relationBytes;
#endif
#line 92
    s32 index = (sourceNode * table->nodeCount + destinationNode) * bytes->stride;
    return *(index + bytes->entries);
}

void Route_ClearGoalList(void *cNavData) {
    CNavData *graph = (CNavData *)cNavData;
    s32 i;
    s32 value = -1;
    for (i = 63; i >= 0; i--) {
        graph->m_nGoalList[i] = value;
    }
}
