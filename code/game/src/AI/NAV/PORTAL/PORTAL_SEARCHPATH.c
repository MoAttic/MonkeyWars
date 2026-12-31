#include <math.h>
#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "stddef.h"
#include "TYPES.H"
#include "AI/NAV/NAV_SETPICKUPGOALWEIGHTS.H"
#include "AI/NAV/PORTAL.H"
#include "AI/NAV/PORTAL/PORTAL_SEARCHPATH.H"

f32 Graphu64_GetSquaredDistance(void *a, void *b);

extern void Route_ClearGoalList(void *);


extern void Nav_AddGoalNode(void *, s32);

extern void Portal_SearchPath(CNavData *, NavigationSearchNode *);

/* The room of every neighbor list here and of the lists callers hand in: a node with more links keeps the first ones. */
enum { NAV_NEIGHBOR_CAPACITY = 64 };

/* Links of these kinds are walked in both directions. */
static __inline__ s32 navigationTwoWay(u8 kind) {
    return kind == 1 || kind == 4 || kind == 7;
}

static __inline__ s32 navigationAppend(s32 *list, s32 count, s32 value) {
    if (count < NAV_NEIGHBOR_CAPACITY) {
        list[count] = value;
        count++;
    }
    return count;
}

/* The nodes whose links lead to nodeKey. A preferred point flagged 2 is also offered back along its own link. */
static s32 navigationAddReverse(const NavigationPortal *portal, s32 nodeKey, s32 preferredNodeKey,
                                const NavigationPoint *preferred, s32 *out, s32 count) {
    if (portal->second == nodeKey) {
        count = navigationAppend(out, count, portal->first);
    }
    if (portal->first == nodeKey && navigationTwoWay(portal->kind)) {
        count = navigationAppend(out, count, portal->second);
    }
    const bool returns = portal->first == nodeKey && portal->second == preferredNodeKey;
    if (returns && preferred != NULL && ((u32)navigation_point_flags(preferred) & 2U) != 0U) {
        count = navigationAppend(out, count, preferredNodeKey);
    }
    return count;
}

/* The nodes a link of nodeKey leads to. A link of kind 6 is not left forward. */
static s32 navigationAddForward(const NavigationPortal *portal, s32 nodeKey, s32 *out, s32 count) {
    if (portal->first == nodeKey && portal->kind != 6) {
        count = navigationAppend(out, count, portal->second);
    }
    if (portal->second == nodeKey && navigationTwoWay(portal->kind)) {
        count = navigationAppend(out, count, portal->first);
    }
    return count;
}

static void navigationSortByDistance(CNavData *graph, NavigationPoint *point, s32 *nodes, s32 count) {
    NavigationBuffer *table = (NavigationBuffer *)graph->points;

    for (s32 j = 0; j < count - 1; j++) {
        for (s32 i = j + 1; i < count; i++) {
            const f32 distance = Graphu64_GetSquaredDistance(&point->position.x, navigationRecord(table, nodes[j]));
            if (Graphu64_GetSquaredDistance(&point->position.x, navigationRecord(table, nodes[i])) < distance) {
                const s32 saved = nodes[j];
                nodes[j] = nodes[i];
                nodes[i] = saved;
            }
        }
    }
}

s32 Portal_CollectDirectedNeighbors(CNavData *graph, s32 nodeKey, s32 preferredNodeKey, s32 *neighborsOut, s32 reverseDirection) {
    NavigationPoint *point = NULL;
    s32 neighborCount = 0;

    if (preferredNodeKey != -1) {
        point = navigationRecord((NavigationBuffer *)graph->points, preferredNodeKey);
    }
    for (s32 k = 0; k < graph->m_nNavLinks; k++) {
        const NavigationPortal *portal = navigationRecord((NavigationBuffer *)graph->m_pusNavLinks, k);

        if (reverseDirection != 0) {
            neighborCount = navigationAddReverse(portal, nodeKey, preferredNodeKey, point, neighborsOut, neighborCount);
        } else {
            neighborCount = navigationAddForward(portal, nodeKey, neighborsOut, neighborCount);
        }
    }
    if (point != NULL) {
        navigationSortByDistance(graph, point, neighborsOut, neighborCount);
    }
    return neighborCount;
}

/* Whether the level table lets a bot go from node "from" to node "to". */
static __inline__ s32 navigationAvailable(const CNavData *obj, s32 from, s32 to, s32 count) {
    const NavigationStridedTableView *table = (const NavigationStridedTableView *)obj->links;
    ptrdiff_t index = (ptrdiff_t)from * count + to;
    return ((const struct PortalLinkAvailabilityView *)(table->data + index * table->stride))->available != 0;
}

s32 Portal_SearchRelatedGoalPath(CNavData *obj, s32 key, s32 requested, void *owner) {
    NavigationSearchNode *node;
    s32 found = 0;
    s32 i;

    for (node = (NavigationSearchNode *)obj->nodes; node != 0; node = (NavigationSearchNode *)node->next) {
        node->value = g_portalResetSearchValue;
        node->state = -1;
        node->extra = 0;
        node->avoidCost = 0;
        node->cost = 0;
        node->estimate = 0;
        node->total = 0;
        node->open = 0;
        node->goal = 0;
        node->parent = 0;
    }

    obj->selected = -1;
    obj->value = g_portalRelatedGoalDefaultValue;
    Route_ClearGoalList(obj);
    Nav_SetPickupGoalWeights(owner);
    Nav_AddGoalNode(obj, requested);

    for (i = 0; i < obj->m_nNavNodes; i++) {
        if (i != requested && navigationAvailable(obj, i, requested, obj->m_nNavNodes)) {
            const NavigationPoint *record = navigationRecord((NavigationBuffer *)obj->points, i);
            if ((navigation_attributes(record) & 0x04300000U) == 0U) {
                Nav_AddGoalNode(obj, i);
                found++;
            }
        }
    }

    if (found == 0) {
        for (i = 0; i < obj->m_nNavNodes; i++) {
            if (i != requested && navigationAvailable(obj, i, requested, obj->m_nNavNodes)) {
                const NavigationPoint *record = navigationRecord((NavigationBuffer *)obj->points, i);
                if (((u32)navigation_point_flags(record) & 0x400U) == 0U) {
                    Nav_AddGoalNode(obj, i);
                }
            }
        }
    }

    for (node = (NavigationSearchNode *)obj->nodes; node != 0; node = (NavigationSearchNode *)node->next) {
        if (node->key == key) {
            break;
        }
    }
    Portal_SearchPath(obj, node);
    return obj->selected = obj->result;
}

extern f32 g_portalFirstGoalEmptyDistance;
s32 Portal_SearchPortalRoute(CNavData *, s32, s32, u8, s32, f32 *, f32);
/* Collects the nodes linked to key, with the link index of each, into out/edges (NAV_NEIGHBOR_CAPACITY long);
 * returns how many. */
static __inline__ s32 navigationNeighbors(CNavData *graph, s32 key, s32 *out, s32 *edges) {
    s32 i;
    s32 count = 0;
    for (i = 0; i < graph->m_nNavLinks; i++) {
        NavigationPortal *portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), i);
        if (portal->first == key && count < NAV_NEIGHBOR_CAPACITY) {
            out[count] = portal->second;
            edges[count] = i;
            count++;
        }
        if (portal->second == key && count < NAV_NEIGHBOR_CAPACITY) {
            out[count] = portal->first;
            edges[count] = i;
            count++;
        }
    }
    return count;
}
/* Returns startNode when one of its own links has portalKind, else the portal node the nearest
 * neighbor route reaches within maxDepth links (-1 when none). */
s32 Portal_FindPortalRoute(CNavData *graph, s32 startNode, u8 portalKind, s32 maxDepth) {
    s32 neighborNodes[NAV_NEIGHBOR_CAPACITY];
    s32 neighborLinks[NAV_NEIGHBOR_CAPACITY];
    f32 distance;
    f32 *origin;
    f32 bestDistance;
    s32 foundNode;
    s32 result;
    s32 index;
    s32 neighborCount;
    NavigationPortal *portal;

    result = -1;
    bestDistance = g_portalFirstGoalEmptyDistance;
    for (index = 0; index < graph->m_nNavLinks; index++) {
        portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), index);
        if (portal->first == startNode && portal->kind == portalKind) return startNode;
    }
    origin = navigationRecord(((NavigationBuffer *)(graph->points)), startNode);
    neighborCount = navigationNeighbors(graph, startNode, neighborNodes, neighborLinks);
    for (index = 0; index < neighborCount; index++) {
        distance = Graphu64_GetSquaredDistance(origin, navigationRecord(((NavigationBuffer *)(graph->points)), neighborNodes[index]));
        foundNode = Portal_SearchPortalRoute(graph, startNode, neighborNodes[index], portalKind, maxDepth - 1, &distance, bestDistance);
        if (foundNode != -1) {
            bestDistance = distance;
            result = foundNode;
        }
    }
    return result;
}

extern f32 g_portalRelatedGoalEmptyDistance;
/* Depth-limited search from currentNode (entered from previousNode): returns currentNode when one of its links
 * has portalKind, else the portal node of the shortest route under distanceLimit (-1 when none); stores that
 * route's length in *routeDistance. */
s32 Portal_SearchPortalRoute(CNavData *graph, s32 previousNode, s32 currentNode, u8 portalKind, s32 remainingDepth, f32 *routeDistance, f32 distanceLimit) {
    s32 neighborNodes[NAV_NEIGHBOR_CAPACITY];
    s32 neighborLinks[NAV_NEIGHBOR_CAPACITY];
    f32 candidateDistance;
    f32 *previousPosition;
    f32 bestDistance;
    s32 result;
    s32 index;
    s32 neighborCount;
    s32 portalNode;
    NavigationPortal *portal;

    bestDistance = g_portalRelatedGoalEmptyDistance;
    result = -1;
    for (index = 0; index < graph->m_nNavLinks; index++) {
        portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), index);
        if (portal->first == currentNode && portal->kind == portalKind) return currentNode;
    }
    /* A depth below zero ends too, so a caller that asks for no link at all cannot recurse without bound. */
    if (remainingDepth <= 0) return -1;
    previousPosition = navigationRecord(((NavigationBuffer *)(graph->points)), previousNode);
    neighborCount = navigationNeighbors(graph, previousNode, neighborNodes, neighborLinks);
    for (index = 0; index < neighborCount; index++) {
        f32 *point = navigationRecord(((NavigationBuffer *)(graph->points)), neighborNodes[index]);
        if (point != previousPosition) {
            candidateDistance = *routeDistance + Graphu64_GetSquaredDistance(previousPosition, point);
            if (candidateDistance < distanceLimit) {
                portalNode = Portal_SearchPortalRoute(graph, currentNode, neighborNodes[index], portalKind, remainingDepth - 1, &candidateDistance, distanceLimit);
            } else {
                portalNode = -1;
            }
            if (portalNode != -1 && candidateDistance < bestDistance) {
                bestDistance = candidateDistance;
                result = portalNode;
            }
        }
    }
    if (bestDistance < distanceLimit) {
        *routeDistance = bestDistance;
    }
    return result;
}

extern f32 g_portalEstimateEmptyDistance;
extern const f32 g_portalExitEstimateEmptyDistance;
extern f32 Graphu64_GetPointDistance(f32 *, f32 *);

f32 Portal_EstimateGoalDistance(CNavData *graph, NavigationSearchNode *node)
{
    s32 neighbors[NAV_NEIGHBOR_CAPACITY];
    s32 portalIds[NAV_NEIGHBOR_CAPACITY];
    NavigationBuffer *points = (NavigationBuffer *)graph->points;
    f32 empty = g_portalEstimateEmptyDistance;
    f32 best = empty;
    s32 goalIndex;
    s32 neighborIndex;
    s32 neighborCount;
    NavigationPoint *origin = navigationRecord(points, node->key);

    for (goalIndex = 0; goalIndex < 64; goalIndex++) {
        s32 goal = graph->m_nGoalList[goalIndex];
        if (goal != -1) {
            f32 distance = Graphu64_GetPointDistance(&origin->position.x, navigationRecord(points, goal));
            if (distance < best || best == empty) {
                best = distance;
            }
        }
    }

    neighborCount = navigationNeighbors(graph, node->key, neighbors, portalIds);
    for (neighborIndex = 0; neighborIndex < neighborCount; neighborIndex++) {
        NavigationPortal *portal = navigationRecord((NavigationBuffer *)graph->m_pusNavLinks, portalIds[neighborIndex]);
        if (portal->kind == 9 && portal->first == node->key) {
            NavigationPoint *exitPoint = navigationRecord(points, portal->second);
            for (goalIndex = 0; goalIndex < 64; goalIndex++) {
                s32 exitGoal = graph->m_nGoalList[goalIndex];
                if (exitGoal != -1) {
                    f32 distance = Graphu64_GetPointDistance(&exitPoint->position.x, navigationRecord(points, exitGoal));
                    if (distance < best || best == g_portalExitEstimateEmptyDistance) {
                        best = distance;
                    }
                }
            }
        }
    }
    return best;
}

extern const f32 g_portalSearchEmptyTotal;
extern f32 g_portalSearchInitialMinimum;
extern f32 g_portalFlaggedNodeCost;

static inline s32 navHasOpenNode(CNavData *graph, s32 status) {
    NavigationSearchNode *node = ((NavigationSearchNode *)(graph->nodes));
    while (node) {
        if (node->open == status) return 1;
        node = ((NavigationSearchNode *)(node->next));
    }
    return 0;
}
static inline NavigationSearchNode *navFindNode(CNavData *graph, s32 key) {
    NavigationSearchNode *node = ((NavigationSearchNode *)(graph->nodes));
    while (node) {
        if (node->key == key) return node;
        node = ((NavigationSearchNode *)(node->next));
    }
    return 0;
}
enum { NAV_NODE_OPEN = 1, NAV_NODE_CLOSED = 2 };

static NavigationSearchNode *navLowestOpenNode(CNavData *graph) {
    NavigationSearchNode *lowest = 0;
    f32 minimum = g_portalSearchInitialMinimum;

    for (NavigationSearchNode *node = (NavigationSearchNode *)graph->nodes; node != 0;
         node = (NavigationSearchNode *)node->next) {
        if (node->open != NAV_NODE_OPEN) {
            continue;
        }
        if (node->total < minimum || minimum == g_portalSearchEmptyTotal) {
            lowest = node;
            minimum = node->total;
        }
    }
    return lowest;
}

/* The cost of walking one link: its length, none through a portal of kind 9, with the penalties of the nodes. */
static f32 navEdgeCost(const NavigationSearchNode *current, const NavigationSearchNode *next,
                       const NavigationPortal *portal, NavigationPoint *destination, NavigationPoint *origin) {
    f32 cost = portal->kind == 9 ? 0.0f : Graphu64_GetPointDistance(&destination->position.x, &origin->position.x);

    cost += next->extra;
    if (current->avoidCost > 0.0f && current->avoidKey == next->key) {
        cost += current->avoidCost;
    }
    if (((u32)navigation_point_flags(destination) & 0x400U) != 0U) {
        cost += g_portalFlaggedNodeCost;
    }
    return cost < 0.0f ? 0.0f : cost;
}

/* Opens a linked node, or reopens it, when the way through current is cheaper. */
static void navRelaxLink(CNavData *graph, NavigationSearchNode *current, s32 neighbor, s32 portalId) {
    NavigationSearchNode *next = navFindNode(graph, neighbor);
    const NavigationPortal *portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), portalId);

    /* A link to a node the level lacks has nothing to relax, and a link from a node to itself would make the
     * node its own parent, which the route walk never leaves. */
    if (next == 0 || next == current) {
        return;
    }
    if (!navigationTwoWay(portal->kind) && portal->first != current->key) {
        return;
    }
    if (portal->kind == 10 || portal->kind == 11) {
        return;
    }
    const f32 cost = current->cost + navEdgeCost(current, next, portal,
                                                 navigationRecord(((NavigationBuffer *)(graph->points)), neighbor),
                                                 navigationRecord(((NavigationBuffer *)(graph->points)), current->key));
    /* A cost that is no number never compares as worse, so it would reopen closed nodes for ever. */
    const bool seen = next->open == NAV_NODE_CLOSED || next->open == NAV_NODE_OPEN;
    const bool dearer = seen && next->cost <= cost;
    if (!isfinite(cost) || dearer) {
        return;
    }
    next->parent = current;
    next->cost = cost;
    next->estimate = Portal_EstimateGoalDistance(graph, next);
    next->total = next->cost + next->estimate;
    next->open = NAV_NODE_OPEN;
}

/* A* search from start over the link graph: repeatedly closes the open node with the lowest total, stores its
 * key in graph->result once it is a goal, otherwise relaxes the cost of every node it links to. The result is -1 when
 * there is no start node or no goal can be reached from it. */
void Portal_SearchPath(CNavData *graph, NavigationSearchNode *start) {
    s32 neighbors[NAV_NEIGHBOR_CAPACITY];
    s32 portals[NAV_NEIGHBOR_CAPACITY];

    graph->result = -1;
    if (start == 0) {
        return;
    }
    start->cost = 0.0f;
    start->estimate = Portal_EstimateGoalDistance(graph, start);
    start->parent = 0;
    start->open = NAV_NODE_OPEN;
    start->total = start->cost + start->estimate;
    while (navHasOpenNode(graph, NAV_NODE_OPEN)) {
        NavigationSearchNode *current = navLowestOpenNode(graph);
        if (current == 0) {
            return;
        }
        current->open = 0;
        if (current->goal != 0) {
            graph->result = current->key;
            return;
        }
        const s32 count = navigationNeighbors(graph, current->key, neighbors, portals);
        for (s32 index = 0; index < count; index++) {
            navRelaxLink(graph, current, neighbors[index], portals[index]);
        }
        current->open = NAV_NODE_CLOSED;
    }
}
