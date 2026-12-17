#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "TYPES.H"
#include "AI/NAV/SEARCH_NODE_STATE.H"

/* Stores an id in the first free (-1) of the object's 64 id slots at 0x38 and flags the node with that
   id in the object's list at 0x24 as active. */




static inline Node *find_node(ObjNavAddGoalNode *obj, int id) {
    Node *node;

#if __SIZEOF_POINTER__ > 4
    for (node = GUEST_GET(obj->list, Node *); node != 0; node = GUEST_GET(node->next, Node *)) {
#else
#line 17
    for (node = obj->list; node != 0; node = node->next) {
#endif
#line 18
        if (node->id == id) {
            return node;
        }
    }
    return 0;
}

void Nav_AddGoalNode(ObjNavAddGoalNode *obj, int id) {
    int i;

    for (i = 0; i < 64; i++) {
        if (obj->ids[i] == -1) {
            obj->ids[i] = id;
            find_node(obj, id)->active = 1;
            return;
        }
    }
}

int Nav_OpenSearchNode(void *navigationSearchNode) {
    NavigationSearchNode *node = navigationSearchNode;
    node->open = 1;
    return 1;
}

void *Nav_TakeLowestCostOpenNode(void *cNavData) {
    CNavData *graph = cNavData;
    NavigationSearchNode *node;
    NavigationSearchNode *best;
    f32 best_value;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(graph->nodes, NavigationSearchNode *);
#else
#line 49
    node = graph->nodes;
#endif
#line 50
    best_value = (-1.0f);
    best = 0;
    if (node != 0) {
        do {
            if (node->open == 1) {
                f32 value = node->total;
                if (value < best_value || best_value == (-1.0f)) {
                    best = node;
                    best_value = value;
                }
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, NavigationSearchNode *);
#else
#line 61
            node = node->next;
#endif
#line 62
        } while (node != 0);
    }
    if (best != 0) {
        best->open = 0;
    }
    return best;
}

/** Set the word at byte offset 0x28 to the state value two. */
void Nav_CloseSearchNode(void *object) {
    NavigationSearchNode *node = object;
    node->open = 2;
}


/** Report whether the word at object offset 0x28 equals two. */
int Nav_IsSearchNodeClosed(void *navigationSearchNode) {
    NavigationSearchNode *node = navigationSearchNode;
    return node->open == 2;
}

s32 Nav_HasOpenSearchNodes(CNavData *cNavData) {
    CNavData *graph = cNavData;
#if __SIZEOF_POINTER__ > 4
    NavigationSearchNode *record = GUEST_GET(graph->nodes, NavigationSearchNode *);
#else
#line 85
    NavigationSearchNode *record = graph->nodes;
#endif
#line 86
    if (record != 0) {
        do {
            if (record->open == 1) {
                return 1;
            }
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, NavigationSearchNode *);
#else
#line 91
            record = record->next;
#endif
#line 92
        } while (record != 0);
    }
    return 0;
}

/** Clear the word at offset 0x28. */
void Nav_ClearSearchNodeStatus(void *controller) {
    ObjRecAt28V2 *record = controller;
    record->state = 0;
}
