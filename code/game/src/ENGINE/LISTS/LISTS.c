#include "LISTS/EXTERNS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "LISTS/LISTS.H"

/* Initializes an empty linked-list header by clearing its two links and count. */
void Lists_ClearHeader(ListHeader *list) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(list->head, 0);
#else
#line 12
    list->head = 0;
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(list->tail, 0);
#else
#line 13
    list->tail = 0;
#endif
#line 14
    list->count = 0;
}
/** Push a node onto the front of a doubly-linked list. */
void Lists_PrependNode(void *listHeader, void *node) {
    if ((((struct ListHeader *) ((s8 *) listHeader))->count) == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListHeader *) ((s8 *) listHeader))->head), node);
#else
#line 19
        (((struct ListHeader *) ((s8 *) listHeader))->head) = node;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListHeader *) ((s8 *) listHeader))->tail), node);
#else
#line 20
        (((struct ListHeader *) ((s8 *) listHeader))->tail) = node;
#endif
#line 21
        (((struct AnimationEventMaskView *) ((s8 *) node))->value) = 0;
        (((struct ResourceKeyView *) ((s8 *) node))->key) = 0;
    } else {
        (((struct Field_void_4 *) ((s8 *) node))->value) = (((struct ListHeader *) ((s8 *) listHeader))->head);
        (((struct AnimationEventMaskView *) ((s8 *) node))->value) = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListPreviousLinkView *) (GUEST_GET(((struct ListHeader *) ((s8 *) listHeader))->head, s8 *)))->previous), node);
#else
#line 26
        (((struct ListPreviousLinkView *) ((s8 *) ((struct ListHeader *) ((s8 *) listHeader))->head))->previous) = node;
#endif
#line 27
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListHeader *) ((s8 *) listHeader))->head), node);
#else
#line 27
        (((struct ListHeader *) ((s8 *) listHeader))->head) = node;
#endif
#line 28
    }
    (((struct ListHeader *) ((s8 *) listHeader))->count) = (((struct ListHeader *) ((s8 *) listHeader))->count) + 1;
}
/** Push a node onto the tail of a doubly-linked list; returns new count. */
s32 Lists_Append(void *listHeader, void *newNode) {
    s32 count;
    if ((((struct ListHeader *) ((s8 *) listHeader))->count) == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListHeader *) ((s8 *) listHeader))->head), newNode);
#else
#line 35
        (((struct ListHeader *) ((s8 *) listHeader))->head) = newNode;
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListHeader *) ((s8 *) listHeader))->tail), newNode);
#else
#line 36
        (((struct ListHeader *) ((s8 *) listHeader))->tail) = newNode;
#endif
#line 37
        (((struct AnimationEventMaskView *) ((s8 *) newNode))->value) = 0;
        (((struct ResourceKeyView *) ((s8 *) newNode))->key) = 0;
    } else {
        (((struct ListPreviousLinkView *) ((s8 *) newNode))->previous) = (((struct ListHeader *) ((s8 *) listHeader))->tail);
        (((struct ResourceKeyView *) ((s8 *) newNode))->key) = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct Field_void_4 *) (GUEST_GET(((struct ListHeader *) ((s8 *) listHeader))->tail, s8 *)))->value), newNode);
#else
#line 42
        (((struct Field_void_4 *) ((s8 *) ((struct ListHeader *) ((s8 *) listHeader))->tail))->value) = newNode;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((((struct ListHeader *) ((s8 *) listHeader))->tail), newNode);
#else
#line 43
        (((struct ListHeader *) ((s8 *) listHeader))->tail) = newNode;
#endif
#line 44
    }
    count = (((struct ListHeader *) ((s8 *) listHeader))->count) + 1;
    (((struct ListHeader *) ((s8 *) listHeader))->count) = count;
    return count;
}
int Lists_Remove(ListLinkHeader *listHeader, ListLink *listLink) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(listLink->prev)!= 0) {
#else
#line 50
    if (listLink->prev != 0) {
#endif
#line 51
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(listLink->prev, ListLink *)->next = listLink->next;
#else
#line 51
        listLink->prev->next = listLink->next;
#endif
#line 52
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(listLink->next)!= 0) {
#else
#line 53
    if (listLink->next != 0) {
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(listLink->next, ListLink *)->prev = listLink->prev;
#else
#line 54
        listLink->next->prev = listLink->prev;
#endif
#line 55
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(listHeader->head, ListLink *)== listLink) {
#else
#line 56
    if (listHeader->head == listLink) {
#endif
#line 57
        listHeader->head = listLink->prev;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(listHeader->tail, ListLink *)== listLink) {
#else
#line 59
    if (listHeader->tail == listLink) {
#endif
#line 60
        listHeader->tail = listLink->next;
    }
    listHeader->count -= 1;
    return listHeader->count;
}
/* Reset a pool list header. */
static inline void clear_list(ListHeader *list) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(list->head, 0);
#else
#line 67
    list->head = 0;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(list->tail, 0);
#else
#line 68
    list->tail = 0;
#endif
#line 69
    list->count = 0;
}
/* Append a free node and return the new list length. */
static inline s32 append(ListHeader *list, ListLink *node) {
    s32 count;
    if (list->count == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(list->head, node);
#else
#line 75
        list->head = node;
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(list->tail, node);
#else
#line 76
        list->tail = node;
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->next, 0);
#else
#line 77
        node->next = 0;
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->prev, 0);
#else
#line 78
        node->prev = 0;
#endif
#line 79
    } else {
        node->next = list->tail;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->prev, 0);
#else
#line 81
        node->prev = 0;
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
        GUEST_SET((GUEST_GET(list->tail, ListLink *))->prev, node);
#else
#line 82
        ((ListLink *)list->tail)->prev = node;
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(list->tail, node);
#else
#line 83
        list->tail = node;
#endif
#line 84
    }
    count = list->count + 1;
    list->count = count;
    return count;
}
/* Reset the free and active headers and link every fixed-size pool node. */
void Lists_InitFromPool(ListHeader *lists, void *pool, s32 stride, s32 count) {
    s32 remaining;
    clear_list(lists);
    clear_list(lists + 1);
    for (remaining = count - 1; remaining != -1; remaining--) {
        append(lists, (ListLink *)pool);
        pool = (char *)pool + stride;
    }
}
ListLink *Lists_MoveHeadToInactiveList(Lists18 *lists) {
    ListLink *node;
    ListLink *tail;
    ListLinkHeader *inactive;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(lists->active.head, ListLink *);
#else
#line 103
    node = lists->active.head;
#endif
#line 104
    if (node != 0) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->prev)!= 0) {
#else
#line 105
        if (node->prev != 0) {
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(node->prev, ListLink *)->next = node->next;
#else
#line 106
            node->prev->next = node->next;
#endif
#line 107
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->next)!= 0) {
#else
#line 108
        if (node->next != 0) {
#endif
#line 109
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(node->next, ListLink *)->prev = node->prev;
#else
#line 109
            node->next->prev = node->prev;
#endif
#line 110
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(lists->active.head, ListLink *)== node) {
#else
#line 111
        if (lists->active.head == node) {
#endif
#line 112
            lists->active.head = node->prev;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(lists->active.tail, ListLink *)== node) {
#else
#line 114
        if (lists->active.tail == node) {
#endif
#line 115
            lists->active.tail = node->next;
        }
        lists->active.count -= 1;
        inactive = &lists->inactive;
        if (inactive->count == 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(inactive->head, node);
#else
#line 120
            inactive->head = node;
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(inactive->tail, node);
#else
#line 121
            inactive->tail = node;
#endif
#line 122
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->next, 0);
#else
#line 122
            node->next = 0;
#endif
#line 123
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->prev, 0);
#else
#line 123
            node->prev = 0;
#endif
#line 124
        } else {
#if __SIZEOF_POINTER__ > 4
            tail = GUEST_GET(inactive->tail, ListLink *);
#else
#line 125
            tail = inactive->tail;
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->prev, 0);
#else
#line 126
            node->prev = 0;
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(node->next, tail);
#else
#line 127
            node->next = tail;
#endif
#line 128
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(inactive->tail, ListLink *)->prev, node);
#else
#line 128
            inactive->tail->prev = node;
#endif
#line 129
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(inactive->tail, node);
#else
#line 129
            inactive->tail = node;
#endif
#line 130
        }
        inactive->count += 1;
    }
    return node;
}
void Lists_MoveNodeToActiveList(Lists18 *lists, ListLink *node) {
    ListLinkHeader *inactive;
    ListLink *tail;
    inactive = &lists->inactive;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(node->prev)!= 0) {
#else
#line 139
    if (node->prev != 0) {
#endif
#line 140
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->prev, ListLink *)->next = node->next;
#else
#line 140
        node->prev->next = node->next;
#endif
#line 141
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(node->next)!= 0) {
#else
#line 142
    if (node->next != 0) {
#endif
#line 143
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->next, ListLink *)->prev = node->prev;
#else
#line 143
        node->next->prev = node->prev;
#endif
#line 144
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(inactive->head, ListLink *)== node) {
#else
#line 145
    if (inactive->head == node) {
#endif
#line 146
        inactive->head = node->prev;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(inactive->tail, ListLink *)== node) {
#else
#line 148
    if (inactive->tail == node) {
#endif
#line 149
        inactive->tail = node->next;
    }
    inactive->count -= 1;
    if (lists->active.count == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(lists->active.head, node);
#else
#line 153
        lists->active.head = node;
#endif
#line 154
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(lists->active.tail, node);
#else
#line 154
        lists->active.tail = node;
#endif
#line 155
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->next, 0);
#else
#line 155
        node->next = 0;
#endif
#line 156
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->prev, 0);
#else
#line 156
        node->prev = 0;
#endif
#line 157
    } else {
#if __SIZEOF_POINTER__ > 4
        tail = GUEST_GET(lists->active.tail, ListLink *);
#else
#line 158
        tail = lists->active.tail;
#endif
#line 159
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->prev, 0);
#else
#line 159
        node->prev = 0;
#endif
#line 160
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->next, tail);
#else
#line 160
        node->next = tail;
#endif
#line 161
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(lists->active.tail, ListLink *)->prev, node);
#else
#line 161
        lists->active.tail->prev = node;
#endif
#line 162
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(lists->active.tail, node);
#else
#line 162
        lists->active.tail = node;
#endif
#line 163
    }
    lists->active.count += 1;
}
s16 Lists_ChooseWeightedEntry(s16 *weightedEntries) {
    s16 *entry;
    s16 *start;
    s32 random;
    s32 total;
    s32 value;
    entry = weightedEntries;
    total = 0;
    start = entry;
    if (*entry != -1) {
        do {
            total += entry[1];
            entry += 2;
        } while (*entry != -1);
    }
    random = Graphu64_NextRandom();
    entry = start;
    value = random % total;
    total = 0;
    while (*entry != -1) {
        total += entry[1];
        if (total >= value) {
            break;
        }
        entry += 2;
    }
    return *entry;
}
/** Clear the leading halfword of the supplied object. */
void Lists_ClearWeightedTable(WeightedTable *object) {
    object->count = 0;
}
s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight)
{
  s16 entryIndex;
  entryIndex = table->count;
  if (entryIndex == 24)
  {
    return 0;
  }
  table->entries[entryIndex][0] = value;
  table->entries[table->count][1] = weight;
  table->count = ((u16) table->count) + 1;
  return 1;
}
s16 Lists_ChooseWeightedTableEntry(WeightedTable *weightedTable) {
    s16 *entry;
    s16 *start;
    s32 random;
    s32 total;
    s32 value;
    if (weightedTable->count == 0) {
        return -1;
    }
    weightedTable->entries[weightedTable->count][0] = -1;
    entry = &weightedTable->entries[0][0];
    total = 0;
    start = entry;
    if (*entry != -1) {
        do {
            total += entry[1];
            entry += 2;
        } while (*entry != -1);
    }
    random = Graphu64_NextRandom();
    entry = start;
    value = random % total;
    total = 0;
    while (*entry != -1) {
        total += entry[1];
        if (total >= value) {
            break;
        }
        entry += 2;
    }
    return *entry;
}
