#include "COMMON/ITEMRECAT20V1.H"
#include <stddef.h>
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/VECTOR4F.H"

/* A node carries two links at byte offsets its list names: one to the node before it and one to the node after it.
 * Every link is a pointer. */
static inline void **link_at(void *node, s32 offset) {
    return (void **)(void *)((u8 *)node + offset);
}

/** Initialize a five-word record. */
void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset) {
    list->prevOffset = prevOffset;
    list->nextOffset = nextOffset;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

void List_PrependIntrusive(void *list, void *node) {
    IntrusiveList *owner = list;
    void *head = owner->head;
    if (head != NULL) {
        *link_at(node, owner->nextOffset) = head;
        *link_at(head, owner->prevOffset) = node;
    } else {
        *link_at(node, owner->nextOffset) = NULL;
        owner->tail = node;
    }
    *link_at(node, owner->prevOffset) = NULL;
    owner->head = node;
    owner->count = owner->count + 1;
}

s32 List_AppendIntrusive(IntrusiveList *list, void *node) {
    void *tail = list->tail;
    s32 count;
    if (tail != NULL) {
        *link_at(node, list->prevOffset) = tail;
        *link_at(tail, list->nextOffset) = node;
    } else {
        *link_at(node, list->prevOffset) = NULL;
        list->head = node;
    }
    *link_at(node, list->nextOffset) = NULL;
    list->tail = node;
    count = list->count + 1;
    list->count = count;
    return count;
}

void List_InsertBeforeIntrusive(void *list, void *anchorNode, void *insertedNode) {
    IntrusiveList *owner = list;
    void *next = *link_at(anchorNode, owner->prevOffset);

    if (next != NULL) {
        *link_at(next, owner->nextOffset) = insertedNode;
        *link_at(insertedNode, owner->prevOffset) = *link_at(anchorNode, owner->prevOffset);
        *link_at(anchorNode, owner->prevOffset) = insertedNode;
        *link_at(insertedNode, owner->nextOffset) = anchorNode;
    } else {
        void *head = owner->head;
        if (head != NULL) {
            *link_at(insertedNode, owner->nextOffset) = head;
            *link_at(head, owner->prevOffset) = insertedNode;
        } else {
            *link_at(insertedNode, owner->nextOffset) = NULL;
            owner->tail = insertedNode;
        }
        *link_at(insertedNode, owner->prevOffset) = NULL;
        owner->head = insertedNode;
    }
    owner->count = owner->count + 1;
}

void List_InsertAfterIntrusive(void *list, void *anchorNode, void *insertedNode) {
    IntrusiveList *owner = list;
    void *next = *link_at(anchorNode, owner->nextOffset);

    if (next != NULL) {
        *link_at(next, owner->prevOffset) = insertedNode;
        *link_at(insertedNode, owner->nextOffset) = *link_at(anchorNode, owner->nextOffset);
        *link_at(anchorNode, owner->nextOffset) = insertedNode;
        *link_at(insertedNode, owner->prevOffset) = anchorNode;
    } else {
        void *tail = owner->tail;
        if (tail != NULL) {
            *link_at(insertedNode, owner->prevOffset) = tail;
            *link_at(tail, owner->nextOffset) = insertedNode;
        } else {
            *link_at(insertedNode, owner->prevOffset) = NULL;
            owner->head = insertedNode;
        }
        *link_at(insertedNode, owner->nextOffset) = NULL;
        owner->tail = insertedNode;
    }
    owner->count = owner->count + 1;
}

/* Unlinks a node from its neighbours and from the list's ends. The node's own links stay as they were. */
static void unlink_node(IntrusiveList *owner, void *node) {
    void *next = *link_at(node, owner->prevOffset);
    void *prev;

    if (next != NULL) {
        *link_at(next, owner->nextOffset) = *link_at(node, owner->nextOffset);
    }
    prev = *link_at(node, owner->nextOffset);
    if (prev != NULL) {
        *link_at(prev, owner->prevOffset) = *link_at(node, owner->prevOffset);
    }
    if (owner->head == node) {
        owner->head = *link_at(node, owner->nextOffset);
    }
    if (owner->tail == node) {
        owner->tail = *link_at(node, owner->prevOffset);
    }
    owner->count = owner->count - 1;
}

void List_RemoveIntrusive(void *list, void *node) {
    unlink_node(list, node);
}

/** Advance the cursor by its stride and decrement its remaining count. */
void List_DropIntrusiveHead(IntrusiveList *list) {
    list->head = *link_at(list->head, list->nextOffset);
    list->count = list->count - 1;
}

/** Advance the cursor by its stride and decrement its remaining count. */
void List_DropIntrusiveTail(IntrusiveList *list) {
    list->tail = *link_at(list->tail, list->prevOffset);
    list->count = list->count - 1;
}

void List_MoveIntrusiveToHead(void *list, void *nodeToMove) {
    IntrusiveList *owner = list;
    void *head;

    unlink_node(owner, nodeToMove);
    head = owner->head;
    if (head != NULL) {
        *link_at(nodeToMove, owner->nextOffset) = head;
        *link_at(head, owner->prevOffset) = nodeToMove;
    } else {
        *link_at(nodeToMove, owner->nextOffset) = NULL;
        owner->tail = nodeToMove;
    }
    *link_at(nodeToMove, owner->prevOffset) = NULL;
    owner->head = nodeToMove;
    owner->count = owner->count + 1;
}

void List_MoveIntrusiveToTail(void *list, void *nodeToMove) {
    IntrusiveList *owner = list;
    void *tail;

    unlink_node(owner, nodeToMove);
    tail = owner->tail;
    if (tail != NULL) {
        *link_at(nodeToMove, owner->prevOffset) = tail;
        *link_at(tail, owner->nextOffset) = nodeToMove;
    } else {
        *link_at(nodeToMove, owner->prevOffset) = NULL;
        owner->head = nodeToMove;
    }
    *link_at(nodeToMove, owner->nextOffset) = NULL;
    owner->tail = nodeToMove;
    owner->count = owner->count + 1;
}

/* Returns a random node of the list, or NULL for an empty list. */
void *List_CountIntrusiveNodes(void *intrusiveList) {
    IntrusiveList *owner = intrusiveList;
    s32 index;
    void *node;

    node = owner->head;
    if (node == NULL || owner->count <= 0) {
        return NULL;
    }
    index = (s32)((u32)Graphu64_NextRandom() % (u32)owner->count);
    index--;
    while (index != -1) {
        node = *link_at(node, owner->nextOffset);
        index--;
    }
    return node;
}

void List_TraverseIntrusiveNodes(IntrusiveList *list) {
    void *node = list->head;
    if (node != NULL) {
        s32 offset = list->nextOffset;
        node = *link_at(node, offset);
        while (node != NULL) {
            node = *link_at(node, offset);
        }
    }
}

int List_ContainsIntrusiveNode(IntrusiveList *list, void *wantedNode) {
    void *node = list->head;
    while (node != NULL) {
        if (node == wantedNode) {
            return 1;
        }
        node = *link_at(node, list->nextOffset);
    }
    return 0;
}
