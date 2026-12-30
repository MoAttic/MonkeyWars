#include <stdlib.h>
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "TYPES.H"
#include "AI/NAV/SEARCH_NODE_STATE.H"
#include "AI/NAV/SEARCHNODE/SEARCHNODE.H"

/* A goal is both an entry in the graph and a flag on its search node. The list holds 64 goals, and a level with more
 * candidate nodes than that searches for the first 64, as the cartridge does. */
void Nav_AddGoalNode(CNavData *graph, int id) {
    for (int i = 0; i < 64; ++i) {
        if (graph->m_nGoalList[i] != -1) continue;
        for (NavigationSearchNode *node = graph->nodes; node; node = node->next) {
            if (node->key == id) {
                graph->m_nGoalList[i] = id;
                node->goal = 1;
                return;
            }
        }
        abort();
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

    node = ((NavigationSearchNode *)(graph->nodes));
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
            node = ((NavigationSearchNode *)(node->next));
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
    NavigationSearchNode *record = ((NavigationSearchNode *)(graph->nodes));
#line 86
    if (record != 0) {
        do {
            if (record->open == 1) {
                return 1;
            }
            record = ((NavigationSearchNode *)(record->next));
#line 92
        } while (record != 0);
    }
    return 0;
}

/** Clear the word at offset 0x28. */
void Nav_ClearSearchNodeStatus(void *controller) {
    NavigationSearchNode *node = controller;
    node->open = 0;
}
