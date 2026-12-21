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
    ((list->head) = (void *)(0));
#line 13
    ((list->tail) = (void *)(0));
#line 14
    list->count = 0;
}
/** Push a node onto the front of a doubly-linked list. */
void Lists_PrependNode(void *listHeader, void *node) {
    if ((((struct ListHeader *) ((s8 *) listHeader))->count) == 0) {
        (((((struct ListHeader *) ((s8 *) listHeader))->head)) = (node));
#line 20
        (((((struct ListHeader *) ((s8 *) listHeader))->tail)) = (node));
#line 21
        (((struct AnimationEventMaskView *) ((s8 *) node))->value) = 0;
        (((struct ResourceKeyView *) ((s8 *) node))->key) = 0;
    } else {
        (((struct Field_void_4 *) ((s8 *) node))->value) = (((struct ListHeader *) ((s8 *) listHeader))->head);
        (((struct AnimationEventMaskView *) ((s8 *) node))->value) = 0;
        (((((struct ListPreviousLinkView *) (((s8 *)(((struct ListHeader *) ((s8 *) listHeader))->head))))->previous)) = (node));
#line 27
        (((((struct ListHeader *) ((s8 *) listHeader))->head)) = (node));
#line 28
    }
    (((struct ListHeader *) ((s8 *) listHeader))->count) = (((struct ListHeader *) ((s8 *) listHeader))->count) + 1;
}
/** Push a node onto the tail of a doubly-linked list; returns new count. */
s32 Lists_Append(void *listHeader, void *newNode) {
    s32 count;
    if ((((struct ListHeader *) ((s8 *) listHeader))->count) == 0) {
        (((((struct ListHeader *) ((s8 *) listHeader))->head)) = (newNode));
#line 36
        (((((struct ListHeader *) ((s8 *) listHeader))->tail)) = (newNode));
#line 37
        (((struct AnimationEventMaskView *) ((s8 *) newNode))->value) = 0;
        (((struct ResourceKeyView *) ((s8 *) newNode))->key) = 0;
    } else {
        (((struct ListPreviousLinkView *) ((s8 *) newNode))->previous) = (((struct ListHeader *) ((s8 *) listHeader))->tail);
        (((struct ResourceKeyView *) ((s8 *) newNode))->key) = 0;
        (((((struct Field_void_4 *) (((s8 *)(((struct ListHeader *) ((s8 *) listHeader))->tail))))->value)) = (newNode));
#line 43
        (((((struct ListHeader *) ((s8 *) listHeader))->tail)) = (newNode));
#line 44
    }
    count = (((struct ListHeader *) ((s8 *) listHeader))->count) + 1;
    (((struct ListHeader *) ((s8 *) listHeader))->count) = count;
    return count;
}
int Lists_Remove(ListLinkHeader *listHeader, ListLink *listLink) {
    if (((uintptr_t)(listLink->prev))!= 0) {
#line 51
        ((ListLink *)(listLink->prev))->next = listLink->next;
#line 52
    }
    if (((uintptr_t)(listLink->next))!= 0) {
#line 54
        ((ListLink *)(listLink->next))->prev = listLink->prev;
#line 55
    }
    if (((ListLink *)(listHeader->head))== listLink) {
#line 57
        listHeader->head = listLink->prev;
    }
    if (((ListLink *)(listHeader->tail))== listLink) {
#line 60
        listHeader->tail = listLink->next;
    }
    listHeader->count -= 1;
    return listHeader->count;
}
/* Reset a pool list header. */
static inline void clear_list(ListHeader *list) {
    ((list->head) = (void *)(0));
#line 68
    ((list->tail) = (void *)(0));
#line 69
    list->count = 0;
}
/* Append a free node and return the new list length. */
static inline s32 append(ListHeader *list, ListLink *node) {
    s32 count;
    if (list->count == 0) {
        ((list->head) = (node));
#line 76
        ((list->tail) = (node));
#line 77
        ((node->next) = (void *)(0));
#line 78
        ((node->prev) = (void *)(0));
#line 79
    } else {
        node->next = list->tail;
        ((node->prev) = (void *)(0));
#line 82
        (((((ListLink *)(list->tail)))->prev) = (node));
#line 83
        ((list->tail) = (node));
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
    node = ((ListLink *)(lists->active.head));
#line 104
    if (node != 0) {
        if (((uintptr_t)(node->prev))!= 0) {
#line 106
            ((ListLink *)(node->prev))->next = node->next;
#line 107
        }
        if (((uintptr_t)(node->next))!= 0) {
#line 109
            ((ListLink *)(node->next))->prev = node->prev;
#line 110
        }
        if (((ListLink *)(lists->active.head))== node) {
#line 112
            lists->active.head = node->prev;
        }
        if (((ListLink *)(lists->active.tail))== node) {
#line 115
            lists->active.tail = node->next;
        }
        lists->active.count -= 1;
        inactive = &lists->inactive;
        if (inactive->count == 0) {
            ((inactive->head) = (node));
#line 121
            ((inactive->tail) = (node));
#line 122
            ((node->next) = (void *)(0));
#line 123
            ((node->prev) = (void *)(0));
#line 124
        } else {
            tail = ((ListLink *)(inactive->tail));
#line 126
            ((node->prev) = (void *)(0));
#line 127
            ((node->next) = (tail));
#line 128
            ((((ListLink *)(inactive->tail))->prev) = (node));
#line 129
            ((inactive->tail) = (node));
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
    if (((uintptr_t)(node->prev))!= 0) {
#line 140
        ((ListLink *)(node->prev))->next = node->next;
#line 141
    }
    if (((uintptr_t)(node->next))!= 0) {
#line 143
        ((ListLink *)(node->next))->prev = node->prev;
#line 144
    }
    if (((ListLink *)(inactive->head))== node) {
#line 146
        inactive->head = node->prev;
    }
    if (((ListLink *)(inactive->tail))== node) {
#line 149
        inactive->tail = node->next;
    }
    inactive->count -= 1;
    if (lists->active.count == 0) {
        ((lists->active.head) = (node));
#line 154
        ((lists->active.tail) = (node));
#line 155
        ((node->next) = (void *)(0));
#line 156
        ((node->prev) = (void *)(0));
#line 157
    } else {
        tail = ((ListLink *)(lists->active.tail));
#line 159
        ((node->prev) = (void *)(0));
#line 160
        ((node->next) = (tail));
#line 161
        ((((ListLink *)(lists->active.tail))->prev) = (node));
#line 162
        ((lists->active.tail) = (node));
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
