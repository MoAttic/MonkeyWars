#include "LISTS/EXTERNS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "LISTS/LISTS.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"

/* Initializes an empty linked-list header by clearing its two links and count. */
void Lists_ClearHeader(ListHeader *list) {
    ((list->head) = (void *)(0));
#line 13
    ((list->tail) = (void *)(0));
#line 14
    list->count = 0;
}
/** Push a node onto the front of a doubly-linked list. */
void Lists_PrependNode(void *listHeader, void *listNode) {
    ListHeader *header = listHeader;
    ListLink *node = listNode;
    if (header->count == 0) {
        header->head = node;
        header->tail = node;
        node->next = 0;
        node->prev = 0;
    } else {
        node->prev = header->head;
        node->next = 0;
        ((ListLink *)header->head)->next = node;
        header->head = node;
    }
    header->count = header->count + 1;
}
/** Push a node onto the tail of a doubly-linked list; returns new count. */
s32 Lists_Append(void *listHeader, void *listNode) {
    ListHeader *header = listHeader;
    ListLink *newNode = listNode;
    s32 count;
    if (header->count == 0) {
        header->head = newNode;
        header->tail = newNode;
        newNode->next = 0;
        newNode->prev = 0;
    } else {
        newNode->next = header->tail;
        newNode->prev = 0;
        ((ListLink *)header->tail)->prev = newNode;
        header->tail = newNode;
    }
    count = header->count + 1;
    header->count = count;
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
/* Reset the free and active headers and link every fixed-size pool node. */
void Lists_InitFromPool(ListHeader *lists, void *pool, s32 stride, s32 count) {
    s32 remaining;
    Lists_ClearHeader(lists);
    Lists_ClearHeader(lists + 1);
    for (remaining = count - 1; remaining != -1; remaining--) {
        Lists_Append(lists, pool);
        pool = (char *)pool + stride;
    }
}
ListLink *Lists_MoveHeadToInactiveList(Lists18 *lists) {
    ListLink *node = ((ListLink *)(lists->active.head));
    if (node != 0) {
        Lists_Remove(&lists->active, node);
        Lists_Append(&lists->inactive, node);
    }
    return node;
}
void Lists_MoveNodeToActiveList(Lists18 *lists, ListLink *node) {
    Lists_Remove(&lists->inactive, node);
    Lists_Append(&lists->active, node);
}
/* Draws one value from a table of value and weight pairs that ends with the value -1. */
static s16 pick_weighted(const s16 *start) {
    const s16 *entry;
    s32 total = 0;
    s32 value;
    for (entry = start; *entry != -1; entry += 2) {
        total += entry[1];
    }
    /* A table with no weight offers no choice. */
    if (total <= 0) {
        return -1;
    }
    value = Graphu64_NextRandom() % total;
    total = 0;
    for (entry = start; *entry != -1; entry += 2) {
        total += entry[1];
        if (total >= value) {
            break;
        }
    }
    return *entry;
}
s16 Lists_ChooseWeightedEntry(s16 *weightedEntries) {
    return pick_weighted(weightedEntries);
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
  table->count = (s16)(table->count + 1);
  return 1;
}
s16 Lists_ChooseWeightedTableEntry(WeightedTable *weightedTable) {
    if (weightedTable->count == 0) {
        return -1;
    }
    weightedTable->entries[weightedTable->count][0] = -1;
    return pick_weighted(&weightedTable->entries[0][0]);
}
