#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "AI/NAV/PORTAL_INITSEARCHNODE.H"
#include "COMMON/POOLED_FLOATS.H"

#if __SIZEOF_POINTER__ > 4
extern struct {N64cGuestPtr pointStorage;} g_navigationGraph;
#else
#line 14
extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, struct {s32 *pointStorage;})
#endif
#line 15


extern void Graphu64_SubtractVectors(CVector3 *out, void *leftVector, void *rightVector);

/** Return the index of the link joining two nodes, accepting reversed links of two-way types, or -1. */






static inline int isTwoWay(Link *link) {
    switch (link->type) {
    case 1:
    case 4:
    case 7:
        return 1;
    }
    return 0;
}

extern unsigned char g_portalDefaultCollisionQuery[];
#define g_portalDefaultCollisionQuery STORAGE_VIEW(g_portalDefaultCollisionQuery, CollisionQuery)

extern unsigned char g_portalModeCollisionQuery[];
#define g_portalModeCollisionQuery STORAGE_VIEW(g_portalModeCollisionQuery, CollisionQuery)

extern unsigned char g_portalNoModelFlagCollisionQuery[];
#define g_portalNoModelFlagCollisionQuery STORAGE_VIEW(g_portalNoModelFlagCollisionQuery, CollisionQuery)

extern CollisionQuery g_portalAlternateCollisionQuery;

extern s32 Insthdr_GetModelCollisionFlag1(void *);

extern s32 Insthdr_IsInactiveOrCollisionOption4(void *);

extern s32 Insthdr_GetModelCollisionFlag8(void *);

extern s32 Unicol_MoveActorWithCollision(ActorInstanceHeader *, CVector3, CollisionQuery *);

/** Return an indexed record from the table referenced by the input. */
void *Portal_GetGraphPoint(void *table, int index) {
#if __SIZEOF_POINTER__ > 4
    char *base = GUEST_GET(*(N64cGuestPtr *)table, char *);
#else
#line 54
    char *base = *(char **)table;
#endif
    int stride = *(int *)base;
    return base + (index * stride + 8);
}

/** Return an indexed record from the table at object offset 0x8. */
void *Portal_GetStridedTableEntry(struct NavigationLinkListView *object, int index) {
#if __SIZEOF_POINTER__ > 4
    char *base = GUEST_GET(object->table, char *);
#else
#line 61
    char *base = (char *)object->table;
#endif
#line 62
    int stride = *(int *)base;
    return base + (index * stride + 8);
}

s32 Portal_IsReversibleLink(Link *link) {
    u8 linkTypeByte;
    s32 linkType;

    linkTypeByte = link->type;
    linkType = linkTypeByte;
    if (linkType == 4) {
        goto ret1;
    }
    if (linkType >= 5) {
        goto ge_5;
    }
    if (linkType == 1) {
        goto ret1;
    }
    goto ret0;
ge_5:
    if (linkType != 7) {
        goto ret0;
    }
ret1:
    return 1;
ret0:
    return 0;
}

void Portal_InitSearchNode(void *searchNode, s32 nodeKey)
{
  NavigationPoint *entry;
  NavigationSearchNode *node = searchNode;
  u16 flags;
  char *nodeStorage;
  s32 *base;
  node->value = g_portalNodeInitialValue;
  node->key = nodeKey;
  node->state = -1;
  node->flags = 0;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET_WORD(node->next, 0);
#else
#line 103
  node->next = 0;
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
  base = GUEST_GET(g_navigationGraph.pointStorage, s32 *);
#else
#line 104
  base = g_navigationGraph.pointStorage;
#endif
#line 105
  nodeStorage = (char *)base + ((nodeKey * (*base)) + 8);
  entry = (NavigationPoint *)nodeStorage;
  flags = navigation_point_flags(entry);
  if (flags & 2)
  {
    node->wait = g_portalNodeWaitAndHeightOffset[0];
  }
#if __SIZEOF_POINTER__ > 4
  GUEST_SET_WORD(node->object, 0);
#else
#line 112
  node->object = 0;
#endif
#line 113
  node->ticks = 0;
  node->delay = 0;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET_WORD(node->platform, 0);
#else
#line 115
  node->platform = 0;
#endif
#line 116
  node->endpoint.x = 0;
  node->endpoint.y = 0;
  node->endpoint.z = 0;
  flags = navigation_point_flags(entry);
  if (flags & 0x40)
  {
    node->ticks = (Graphu64_NextRandom() % 5) + 5;
  }
  flags = navigation_point_flags(entry);
  if (flags & 0x80)
  {
    node->delay = (Graphu64_NextRandom() % 5) + 5;
  }
}

s32 Portal_FindNearestPointIndex(struct NavigationSearchGraphView *pointSet, void *point) {
    CVector3 offset;
    f32 distanceSq;
    f32 bestDistanceSq;
    void *items;
    s32 stride;
    s32 index;
    s32 bestIndex;

    bestIndex = -1;
    bestDistanceSq = 0.0f;
    index = 0;
    if (pointSet->count > 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            items = GUEST_GET(pointSet->records, void *);
#else
#line 145
            items = pointSet->records;
#endif
#line 146
            stride = *(s32 *)items;
            Graphu64_SubtractVectors(&offset, point, (char *)items + (index * stride + 8));
            distanceSq = (offset.x * offset.x) + (offset.y * offset.y) + (offset.z * offset.z);
            if ((bestIndex < 0) || (distanceSq < bestDistanceSq)) {
                bestIndex = index;
                bestDistanceSq = distanceSq;
            }
            index += 1;
        } while (index < pointSet->count);
    }
    return bestIndex;
}

int Portal_FindLinkIndex(Graph *graph, int from, int to) {
    int i;
    Link *link;

    for (i = 0; i < graph->count; i++) {
#if __SIZEOF_POINTER__ > 4
        link = (Link *)((char *)&GUEST_GET(graph->links, struct LinkTable *)->first + i * GUEST_GET(graph->links, NavigationStridedTableView *)->stride);
#else
#line 164
        link = (Link *)((char *)&graph->links->first + i * graph->links->stride);
#endif
#line 165
        if (link->from == from && link->to == to) {
            return i;
        }
        if (link->to == from && link->from == to && isTwoWay(link)) {
            return i;
        }
        if (link->to == from && link->from == to && link->type == 6) {
            return i;
        }
    }
    return -1;
}

s32 Portal_CollectIncidentLinks(NavigationLinkListView *list, s32 value, s32 *partners, s32 *indices) {
    s32 i;
    s32 found;

    i = 0;
    found = 0;
    if (list->count > 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            s32 product = i * GUEST_GET(list->table, struct IntPair *)->first;
#else
#line 186
            s32 product = i * list->table->first;
#endif
#line 187
            s32 offset = product + 8;
            u16 *entry;
            u16 *other_entry;

#if __SIZEOF_POINTER__ > 4
            entry = (u16 *)(GUEST_GET(list->table, char *) + offset);
#else
#line 191
            entry = (u16 *)((char *)list->table + offset);
#endif
#line 192
            other_entry = entry;

            if (entry[0] == value) {
                found++;
                *partners = entry[1];
                *indices = i;
                indices++;
                partners++;
            }
            if (other_entry[1] == value) {
                found++;
                *partners = other_entry[0];
                *indices = i;
                indices++;
                partners++;
            }
            i++;
        } while (i < list->count);
    }
    return found;
}

s32 Portal_IsNodeMovementBlocked(s32 **nodeStorage, ActorInstanceHeader *instance, s32 nodeKey) {
    CVector3 position;
    CollisionQuery collision;
    ActorInstanceHeader saved;
    s32 first_test;
    s32 result;
    s32 *table;
    void *entry;

#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(*(N64cGuestPtr *)nodeStorage, s32 *);
#else
    table = *nodeStorage;
#endif
    entry = (u8 *)table + ((nodeKey * table[0]) + 8);
    position = *(CVector3 *)entry;
    position.y += g_portalNodeWaitAndHeightOffset[1];

    if ((((LevelActor *)instance)->kind == 1) && (((LevelActor *)instance)->flags & 0x300000)) {
        collision = g_portalAlternateCollisionQuery;
    } else {
        first_test = Insthdr_GetModelCollisionFlag1(instance);
        if (Insthdr_IsInactiveOrCollisionOption4(instance) == 0) {
            if (first_test != 0) {
                collision = g_portalModeCollisionQuery;
            } else {
                collision = g_portalAlternateCollisionQuery;
            }
        } else if (Insthdr_GetModelCollisionFlag8(instance) == 0) {
            collision = g_portalNoModelFlagCollisionQuery;
        } else {
            collision = g_portalDefaultCollisionQuery;
        }
    }
    collision.w[0] = 0x4000;
    saved = *instance;
    result = Unicol_MoveActorWithCollision(instance, position, &collision);
    *instance = saved;
    return result == 0;
}

void *Portal_FindSearchNode(char *object, s32 current) {
    CNavData *graph = (CNavData *)object;
#if __SIZEOF_POINTER__ > 4
    NavigationSearchNode *record = GUEST_GET(graph->nodes, NavigationSearchNode *);
#else
#line 253
    NavigationSearchNode *record = graph->nodes;
#endif
#line 254
    if (record != 0) {
        do {
            if (record->key == current) {
                return record;
            }
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, NavigationSearchNode *);
#else
#line 259
            record = record->next;
#endif
#line 260
        } while (record != 0);
    }
    return 0;
}

void Portal_ResetSearchState(struct NavigationSearchGraphView *graph) {
    struct NavigationSearchNodeView *node;
    f32 k;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(graph->nodes, struct NavigationSearchNodeView *);
#else
#line 269
    node = graph->nodes;
#endif
#line 270
    if (node != 0) {
        k = (-1.0f);
        do {
            node->value = k;
            node->state = -1;
            node->extra = 0;
            node->cost = 0;
            node->estimate = 0;
            node->total = 0;
            node->open = 0;
            node->goal = 0;
            node->parent = 0;
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, struct NavigationSearchNodeView *);
#else
#line 282
            node = node->next;
#endif
#line 283
        } while (node != 0);
    }
    graph->value = (-1.0f);
    graph->selected = -1;
}
