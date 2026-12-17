#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "COMMON/VECTOR4F.H"

/** Initialize a five-word record. */
void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset) {
    list->prevOffset = prevOffset;
    list->nextOffset = nextOffset;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(list->tail, 0);
    GUEST_SET_WORD(list->head, 0);
#else
#line 12
    list->tail = 0;
    list->head = 0;
#endif
#line 14
    list->count = 0;
}

void List_PrependIntrusive(void *list, void *node) {
    IntrusiveList *owner = list;
#if __SIZEOF_POINTER__ > 4
    char *head = GUEST_GET(owner->head, char *);
    if (head != 0) {
        GUEST_STORE_AT(node, owner->nextOffset, head);
        GUEST_STORE_AT(head, owner->prevOffset, node);
    } else {
        GUEST_STORE_AT(node, owner->nextOffset, 0);
        GUEST_SET(owner->tail, node);
    }
    GUEST_STORE_AT(node, owner->prevOffset, 0);
    GUEST_SET(owner->head, node);
    owner->count = owner->count + 1;
#else
#line 19
    char *head;
    head = owner->head;
    if (head != 0) {
        *(char **)((char *)node + owner->nextOffset) = head;
        *(void **)((char *)owner->head + owner->prevOffset) = node;
    } else {
        *(void **)((char *)node + owner->nextOffset) = 0;
        owner->tail = node;
    }
    *(void **)((char *)node + owner->prevOffset) = 0;
    owner->head = node;
    owner->count = owner->count + 1;
#endif
#line 31
}

s32 List_AppendIntrusive(IntrusiveList *list, void *node) {
#if __SIZEOF_POINTER__ > 4
    void *tail = GUEST_GET(list->tail, void *);
    s32 count;
    if (tail != 0) {
        GUEST_STORE_AT(node, list->prevOffset, tail);
        GUEST_STORE_AT(tail, list->nextOffset, node);
    } else {
        GUEST_STORE_AT(node, list->prevOffset, 0);
        GUEST_SET(list->head, node);
    }
    GUEST_STORE_AT(node, list->nextOffset, 0);
    GUEST_SET(list->tail, node);
    count = list->count + 1;
    list->count = count;
    return count;
#else
#line 34
    void **prevLink;
    void **tailLink;
    void **nextLink;
    void *tail;
    s32 count;

    tail = list->tail;
    if (tail != 0) {
        prevLink = node + list->prevOffset;
        *prevLink = tail;
        tailLink = list->tail + list->nextOffset;
        *tailLink = node;
    } else {
        prevLink = node + list->prevOffset;
        *prevLink = 0;
        list->head = node;
    }
    nextLink = node + list->nextOffset;
    *nextLink = 0;
    list->tail = node;
    count = list->count + 1;
    list->count = count;
    return count;
#endif
#line 57
}

void List_InsertBeforeIntrusive(void *list, s32 anchorNode, s32 insertedNode) {
    char *o = (char *) list;
#if __SIZEOF_POINTER__ > 4
    s32 next = *GUEST_PTR((anchorNode + ((IntrusiveList *)o)->prevOffset), s32 *);
#else
#line 61
    s32 next = *(s32 *) (anchorNode + ((IntrusiveList *)o)->prevOffset);
#endif
#line 62
    s32 v0;

    if (next != 0) {
        s32 off8;
#if __SIZEOF_POINTER__ > 4
        *GUEST_PTR((next + ((IntrusiveList *)o)->nextOffset), s32 *) = insertedNode;
        off8 = ((IntrusiveList *)o)->prevOffset;
        *GUEST_PTR((insertedNode + off8), s32 *) = *GUEST_PTR((anchorNode + off8), s32 *);
        *GUEST_PTR((anchorNode + ((IntrusiveList *)o)->prevOffset), s32 *) = insertedNode;
        *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->nextOffset), s32 *) = anchorNode;
#else
#line 66
        *(s32 *) (next + ((IntrusiveList *)o)->nextOffset) = insertedNode;
        off8 = ((IntrusiveList *)o)->prevOffset;
        *(s32 *) (insertedNode + off8) = *(s32 *) (anchorNode + off8);
        *(s32 *) (anchorNode + ((IntrusiveList *)o)->prevOffset) = insertedNode;
        *(s32 *) (insertedNode + ((IntrusiveList *)o)->nextOffset) = anchorNode;
#endif
#line 71
        v0 = ((IntrusiveList *)o)->count + 1;
    } else {
#if __SIZEOF_POINTER__ > 4
        s32 tail = (s32)GUEST_GET_WORD(((IntrusiveList *)o)->head);
#else
#line 73
        s32 tail = GUEST_WORD(int, ((IntrusiveList *)o)->head);
#endif
#line 74
        if (tail != 0) {
#if __SIZEOF_POINTER__ > 4
            *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->nextOffset), s32 *) = tail;
            *GUEST_PTR((tail + ((IntrusiveList *)o)->prevOffset), s32 *) = insertedNode;
        } else {
            *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->nextOffset), s32 *) = 0;
            GUEST_SET_WORD(((IntrusiveList *)o)->tail, insertedNode);
        }
        *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->prevOffset), s32 *) = 0;
#else
#line 75
            *(s32 *) (insertedNode + ((IntrusiveList *)o)->nextOffset) = tail;
            *(s32 *) (((IntrusiveList *)o)->head + ((IntrusiveList *)o)->prevOffset) = insertedNode;
        } else {
            *(s32 *) (insertedNode + ((IntrusiveList *)o)->nextOffset) = 0;
            ((IntrusiveList *)o)->tail = GUEST_PTR(insertedNode, void *);
        }
        *(s32 *) (insertedNode + ((IntrusiveList *)o)->prevOffset) = 0;
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(((IntrusiveList *)o)->head, insertedNode);
#else
#line 82
        ((IntrusiveList *)o)->head = GUEST_PTR(insertedNode, void *);
#endif
#line 83
        v0 = ((IntrusiveList *)o)->count + 1;
    }
    ((IntrusiveList *)o)->count = v0;
}

void List_InsertAfterIntrusive(void *list, s32 anchorNode, s32 insertedNode) {
    char *o = (char *) list;
#if __SIZEOF_POINTER__ > 4
    s32 next = *GUEST_PTR((anchorNode + ((IntrusiveList *)o)->nextOffset), s32 *);
#else
#line 90
    s32 next = *(s32 *) (anchorNode + ((IntrusiveList *)o)->nextOffset);
#endif
#line 91
    s32 v0;

    if (next != 0) {
        s32 offC;
#if __SIZEOF_POINTER__ > 4
        *GUEST_PTR((next + ((IntrusiveList *)o)->prevOffset), s32 *) = insertedNode;
        offC = ((IntrusiveList *)o)->nextOffset;
        *GUEST_PTR((insertedNode + offC), s32 *) = *GUEST_PTR((anchorNode + offC), s32 *);
        *GUEST_PTR((anchorNode + ((IntrusiveList *)o)->nextOffset), s32 *) = insertedNode;
        *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->prevOffset), s32 *) = anchorNode;
#else
#line 95
        *(s32 *) (next + ((IntrusiveList *)o)->prevOffset) = insertedNode;
        offC = ((IntrusiveList *)o)->nextOffset;
        *(s32 *) (insertedNode + offC) = *(s32 *) (anchorNode + offC);
        *(s32 *) (anchorNode + ((IntrusiveList *)o)->nextOffset) = insertedNode;
        *(s32 *) (insertedNode + ((IntrusiveList *)o)->prevOffset) = anchorNode;
#endif
#line 100
        v0 = ((IntrusiveList *)o)->count + 1;
    } else {
#if __SIZEOF_POINTER__ > 4
        s32 head = (s32)GUEST_GET_WORD(((IntrusiveList *)o)->tail);
#else
#line 102
        s32 head = GUEST_WORD(int, ((IntrusiveList *)o)->tail);
#endif
#line 103
        if (head != 0) {
#if __SIZEOF_POINTER__ > 4
            *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->prevOffset), s32 *) = head;
            *GUEST_PTR((head + ((IntrusiveList *)o)->nextOffset), s32 *) = insertedNode;
        } else {
            *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->prevOffset), s32 *) = 0;
            GUEST_SET_WORD(((IntrusiveList *)o)->head, insertedNode);
        }
        *GUEST_PTR((insertedNode + ((IntrusiveList *)o)->nextOffset), s32 *) = 0;
#else
#line 104
            *(s32 *) (insertedNode + ((IntrusiveList *)o)->prevOffset) = head;
            *(s32 *) (((IntrusiveList *)o)->tail + ((IntrusiveList *)o)->nextOffset) = insertedNode;
        } else {
            *(s32 *) (insertedNode + ((IntrusiveList *)o)->prevOffset) = 0;
            ((IntrusiveList *)o)->head = GUEST_PTR(insertedNode, void *);
        }
        *(s32 *) (insertedNode + ((IntrusiveList *)o)->nextOffset) = 0;
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(((IntrusiveList *)o)->tail, insertedNode);
#else
#line 111
        ((IntrusiveList *)o)->tail = GUEST_PTR(insertedNode, void *);
#endif
#line 112
        v0 = ((IntrusiveList *)o)->count + 1;
    }
    ((IntrusiveList *)o)->count = v0;
}

void List_RemoveIntrusive(void *list, void *node) {
    IntrusiveList *owner = list;
#if __SIZEOF_POINTER__ > 4
    char *next = GUEST_LOAD_AT(node, owner->prevOffset, char *);
    char *prev;
    u32 nodeWord = GUEST_WORD(u32, node);
    if (next != 0) {
        s32 off = owner->nextOffset;
        *(u32 *)(next + off) = *(u32 *)((char *)node + off);
    }
    prev = GUEST_LOAD_AT(node, owner->nextOffset, char *);
    if (prev != 0) {
        s32 off = owner->prevOffset;
        *(u32 *)(prev + off) = *(u32 *)((char *)node + off);
    }
    if (GUEST_GET_WORD(owner->head) == nodeWord) {
        GUEST_SET_WORD(owner->head, *(u32 *)((char *)node + owner->nextOffset));
    }
    if (GUEST_GET_WORD(owner->tail) == nodeWord) {
        GUEST_SET_WORD(owner->tail, *(u32 *)((char *)node + owner->prevOffset));
    }
    owner->count = owner->count - 1;
#else
#line 199
    char *next;
    char *prev;
    next = *(char **)((char *)node + owner->prevOffset);
    if (next != 0) {
        s32 off = owner->nextOffset;
        *(char **)(next + off) = *(char **)((char *)node + off);
    }
    prev = *(char **)((char *)node + owner->nextOffset);
    if (prev != 0) {
        s32 off = owner->prevOffset;
        *(char **)(prev + off) = *(char **)((char *)node + off);
    }
    if (owner->head == node) {
        owner->head = *(void **)((char *)node + owner->nextOffset);
    }
    if (owner->tail == node) {
        owner->tail = *(void **)((char *)node + owner->prevOffset);
    }
    owner->count = owner->count - 1;
#endif
#line 218
}

/** Advance the cursor by its stride and decrement its remaining count. */
void List_DropIntrusiveHead(IntrusiveList *list) {
#if __SIZEOF_POINTER__ > 4
    char *cursor = GUEST_GET(list->head, char *);
    int stride = list->nextOffset;
    u32 value = *(u32 *)(cursor + stride);
    int count = list->count - 1;
    list->count = count;
    GUEST_SET_WORD(list->head, value);
#else
#line 222
    char *cursor = list->head;
    int stride = list->nextOffset;
    int value = *(int *)(cursor + stride);
    int count = list->count - 1;
    list->count = count;
    list->head = GUEST_PTR(value, void *);
#endif
#line 148
}

/** Advance the cursor by its stride and decrement its remaining count. */
void List_DropIntrusiveTail(IntrusiveList *list) {
#if __SIZEOF_POINTER__ > 4
    char *cursor = GUEST_GET(list->tail, char *);
    int stride = list->prevOffset;
    u32 value = *(u32 *)(cursor + stride);
    int count = list->count - 1;
    list->count = count;
    GUEST_SET_WORD(list->tail, value);
#else
#line 238
    char *cursor = list->tail;
    int stride = list->prevOffset;
    int value = *(int *)(cursor + stride);
    int count = list->count - 1;
    list->count = count;
    list->tail = GUEST_PTR(value, void *);
#endif
#line 158
}

void List_MoveIntrusiveToHead(void *list, s32 nodeToMove) {
    char *o = (char *)list;
    s32 next;
    s32 prev;
    s32 head;

#if __SIZEOF_POINTER__ > 4
    next = *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), s32 *);
    if (next != 0) {
        s32 off = ((IntrusiveList *)o)->nextOffset;
        *GUEST_PTR((next + off), s32 *) = *GUEST_PTR((nodeToMove + off), s32 *);
    }
    prev = *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), s32 *);
    if (prev != 0) {
        s32 off = ((IntrusiveList *)o)->prevOffset;
        *GUEST_PTR((prev + off), s32 *) = *GUEST_PTR((nodeToMove + off), s32 *);
    }
    if (GUEST_GET_WORD(((IntrusiveList *)o)->head) == (u32)nodeToMove) {
        GUEST_SET_WORD(((IntrusiveList *)o)->head, *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), u32 *));
    }
    if (GUEST_GET_WORD(((IntrusiveList *)o)->tail) == (u32)nodeToMove) {
        GUEST_SET_WORD(((IntrusiveList *)o)->tail, *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), u32 *));
#else
#line 166
    next = *(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset);
    if (next != 0) {
        s32 off = ((IntrusiveList *)o)->nextOffset;
        *(s32 *)(next + off) = *(s32 *)(nodeToMove + off);
    }
    prev = *(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset);
    if (prev != 0) {
        s32 off = ((IntrusiveList *)o)->prevOffset;
        *(s32 *)(prev + off) = *(s32 *)(nodeToMove + off);
    }
    if (((IntrusiveList *)o)->head == nodeToMove) {
        ((IntrusiveList *)o)->head = GUEST_PTR(*(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset), void *);
    }
    if (((IntrusiveList *)o)->tail == nodeToMove) {
        ((IntrusiveList *)o)->tail = GUEST_PTR(*(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset), void *);
#endif
#line 181
    }
    ((IntrusiveList *)o)->count = ((IntrusiveList *)o)->count - 1;

#if __SIZEOF_POINTER__ > 4
    head = (s32)GUEST_GET_WORD(((IntrusiveList *)o)->head);
#else
#line 184
    head = GUEST_WORD(int, ((IntrusiveList *)o)->head);
#endif
#line 185
    if (head != 0) {
#if __SIZEOF_POINTER__ > 4
        *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), s32 *) = head;
        *GUEST_PTR((head + ((IntrusiveList *)o)->prevOffset), s32 *) = nodeToMove;
    } else {
        *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), s32 *) = 0;
        GUEST_SET_WORD(((IntrusiveList *)o)->tail, nodeToMove);
    }
    *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), s32 *) = 0;
#else
#line 186
        *(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset) = head;
        *(s32 *)(((IntrusiveList *)o)->head + ((IntrusiveList *)o)->prevOffset) = nodeToMove;
    } else {
        *(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset) = 0;
        ((IntrusiveList *)o)->tail = GUEST_PTR(nodeToMove, void *);
    }
    *(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset) = 0;
#endif
#line 193
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(((IntrusiveList *)o)->head, nodeToMove);
#else
#line 193
    ((IntrusiveList *)o)->head = GUEST_PTR(nodeToMove, void *);
#endif
#line 194
    ((IntrusiveList *)o)->count = ((IntrusiveList *)o)->count + 1;
}

void List_MoveIntrusiveToTail(void *list, s32 nodeToMove) {
    char *o = (char *)list;
    s32 next;
    s32 prev;
    s32 tail;

#if __SIZEOF_POINTER__ > 4
    next = *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), s32 *);
    if (next != 0) {
        s32 off = ((IntrusiveList *)o)->nextOffset;
        *GUEST_PTR((next + off), s32 *) = *GUEST_PTR((nodeToMove + off), s32 *);
    }
    prev = *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), s32 *);
    if (prev != 0) {
        s32 off = ((IntrusiveList *)o)->prevOffset;
        *GUEST_PTR((prev + off), s32 *) = *GUEST_PTR((nodeToMove + off), s32 *);
    }
    if (GUEST_GET_WORD(((IntrusiveList *)o)->head) == (u32)nodeToMove) {
        GUEST_SET_WORD(((IntrusiveList *)o)->head, *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), u32 *));
    }
    if (GUEST_GET_WORD(((IntrusiveList *)o)->tail) == (u32)nodeToMove) {
        GUEST_SET_WORD(((IntrusiveList *)o)->tail, *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), u32 *));
#else
#line 203
    next = *(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset);
    if (next != 0) {
        s32 off = ((IntrusiveList *)o)->nextOffset;
        *(s32 *)(next + off) = *(s32 *)(nodeToMove + off);
    }
    prev = *(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset);
    if (prev != 0) {
        s32 off = ((IntrusiveList *)o)->prevOffset;
        *(s32 *)(prev + off) = *(s32 *)(nodeToMove + off);
    }
    if (((IntrusiveList *)o)->head == nodeToMove) {
        ((IntrusiveList *)o)->head = GUEST_PTR(*(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset), void *);
    }
    if (((IntrusiveList *)o)->tail == nodeToMove) {
        ((IntrusiveList *)o)->tail = GUEST_PTR(*(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset), void *);
#endif
#line 218
    }
    ((IntrusiveList *)o)->count = ((IntrusiveList *)o)->count - 1;

#if __SIZEOF_POINTER__ > 4
    tail = (s32)GUEST_GET_WORD(((IntrusiveList *)o)->tail);
#else
#line 221
    tail = GUEST_WORD(int, ((IntrusiveList *)o)->tail);
#endif
#line 222
    if (tail != 0) {
#if __SIZEOF_POINTER__ > 4
        *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), s32 *) = tail;
        *GUEST_PTR((tail + ((IntrusiveList *)o)->nextOffset), s32 *) = nodeToMove;
    } else {
        *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->prevOffset), s32 *) = 0;
        GUEST_SET_WORD(((IntrusiveList *)o)->head, nodeToMove);
    }
    *GUEST_PTR((nodeToMove + ((IntrusiveList *)o)->nextOffset), s32 *) = 0;
#else
#line 223
        *(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset) = tail;
        *(s32 *)(((IntrusiveList *)o)->tail + ((IntrusiveList *)o)->nextOffset) = nodeToMove;
    } else {
        *(s32 *)(nodeToMove + ((IntrusiveList *)o)->prevOffset) = 0;
        ((IntrusiveList *)o)->head = GUEST_PTR(nodeToMove, void *);
    }
    *(s32 *)(nodeToMove + ((IntrusiveList *)o)->nextOffset) = 0;
#endif
#line 230
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(((IntrusiveList *)o)->tail, nodeToMove);
#else
#line 230
    ((IntrusiveList *)o)->tail = GUEST_PTR(nodeToMove, void *);
#endif
#line 231
    ((IntrusiveList *)o)->count = ((IntrusiveList *)o)->count + 1;
}





void *List_CountIntrusiveNodes(void *intrusiveList) {
    s32 index;
    s32 offset;
    void *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((IntrusiveList *)intrusiveList)->head, void *);
#else
#line 423
    node = ((IntrusiveList *)intrusiveList)->head;
#endif
#line 424
    if (node == 0) {
        return 0;
    }
    index = Graphu64_NextRandom() % (u32)((IntrusiveList *)intrusiveList)->count;
    index--;
    if (index != -1) {
        offset = ((IntrusiveList *)intrusiveList)->nextOffset;
        do {
#if __SIZEOF_POINTER__ > 4
            node = GUEST_LOAD_AT(node, offset, void *);
#else
#line 432
            { u8 *cursor = (u8 *)node; cursor += offset; node = *(void **)cursor; }
#endif
#line 433
            index--;
        } while (index != -1);
    }
    return node;
}

void List_TraverseIntrusiveNodes(IntrusiveList *list) {
#if __SIZEOF_POINTER__ > 4
    s32 node = (s32)GUEST_GET_WORD(list->head);
#else
#line 260
    s32 node = GUEST_WORD(int, list->head);
#endif
#line 261
    if (node != 0) {
        s32 offset = list->nextOffset;
#if __SIZEOF_POINTER__ > 4
        node = *GUEST_PTR((node + offset), s32 *);
        while (node != 0) {
            node = *GUEST_PTR((node + offset), s32 *);
#else
#line 263
        node = *(s32 *)(node + offset);
        while (node != 0) {
            node = *(s32 *)(node + offset);
#endif
#line 266
        }
    }
}

int List_ContainsIntrusiveNode(IntrusiveList *list, int wantedNode) {
#if __SIZEOF_POINTER__ > 4
    int node = (int)GUEST_GET_WORD(list->head);
#else
#line 271
    int node = GUEST_WORD(int, list->head);
#endif
#line 272
    if (node != 0) {
        do {
            if (node == wantedNode) {
                return 1;
            }
#if __SIZEOF_POINTER__ > 4
            node = *GUEST_PTR((node + list->nextOffset), int *);
#else
#line 277
            node = *(int *)(node + list->nextOffset);
#endif
#line 278
        } while (node != 0);
    }
    return 0;
}
