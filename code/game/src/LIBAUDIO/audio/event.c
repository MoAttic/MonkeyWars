#include "LIBAUDIO/libaudio.h"


                  /* osSetIntMask */


            /* alUnlink */


void alEvtqNew(ALEventQueue *eventQueue, ALEventListItem *eventStorage, s32 eventCapacity) {
    ALEventQueue *queue = eventQueue;
    s32 i;
    char *p;

    i = 0;
    queue->eventCount = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(queue->allocList.next, 0);
#else
#line 17
    queue->allocList.next = 0;
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(queue->allocList.prev, 0);
#else
#line 18
    queue->allocList.prev = 0;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(queue->freeList.next, 0);
#else
#line 19
    queue->freeList.next = 0;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(queue->freeList.prev, 0);
#else
#line 20
    queue->freeList.prev = 0;
#endif
#line 21
    if (eventCapacity > 0) {
        p = (char *)eventStorage;
        do {
            alLink(p, eventQueue);
            i += 1;
            p += 0x1C;
        } while (i < eventCapacity);
    }
}

ALMicroTime alEvtqNextEvent(ALEventQueue *eventQueue, ALEvent *outputEvent) {
    void *node;
    s32 saved;
    s32 result;

    saved = osSetIntMask(1);
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((ALEventQueue *)eventQueue)->allocList.next, void *);
#else
#line 37
    node = ((ALEventQueue *)eventQueue)->allocList.next;
#endif
#line 38
    if (node != 0) {
        alUnlink(node);
        ((void (*)(void *, void *, s32))alCopy)(&((ALEventListItem *)node)->evt, outputEvent, 0x10);
        alLink(node, eventQueue);
        result = ((ALEventListItem *)node)->delta;
    } else {
        outputEvent->type = -1;
        result = 0;
    }
    osSetIntMask(saved);
    return result;
}

  /* alLink */
 /* alCopy */

void alEvtqPostEvent(ALEventQueue *evtq, ALEvent *evt, s32 delta)
{
    ALEventListItem *item;
    ALEventListItem *nextItem;
    ALLink *node;
    s32 postAtEnd = 0;
    s32 mask;

    mask = osSetIntMask(1);

#if __SIZEOF_POINTER__ > 4
    item = GUEST_GET(evtq->freeList.next, ALEventListItem *);
#else
#line 64
    item = (ALEventListItem *)evtq->freeList.next;
#endif
#line 65
    if (!item) {
        osSetIntMask(mask);
        return;
    }

    alUnlink((ALLink *)item);
    ((void (*)(void *, void *, s32))alCopy)(evt, &item->evt, sizeof(*evt));

    if (delta == 0x7FFFFFFF)
        postAtEnd = -1;

#if __SIZEOF_POINTER__ > 4
    for (node = &evtq->allocList; node != 0; node = GUEST_GET(node->next, ALLink *)) {
#else
#line 76
    for (node = &evtq->allocList; node != 0; node = node->next) {
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
        if (!GUEST_GET_WORD(node->next)) {
#else
#line 77
        if (!node->next) {
#endif
#line 78
            if (postAtEnd)
                item->delta = 0;
            else
                item->delta = delta;
            alLink((ALLink *)item, node);
            break;
        } else {
#if __SIZEOF_POINTER__ > 4
            nextItem = GUEST_GET(node->next, ALEventListItem *);
#else
#line 85
            nextItem = (ALEventListItem *)node->next;
#endif
#line 86

            if (delta < nextItem->delta) {
                item->delta = delta;
                nextItem->delta -= delta;

                alLink((ALLink *)item, node);
                break;
            }

            delta -= nextItem->delta;
        }
    }

    osSetIntMask(mask);
}

void alEvtqFlush(ALEventQueue *previousNode) {
    ALEventQueue *queue = previousNode;
    ALLink *cur;
    ALLink *next;
    s32 saved;

    saved = osSetIntMask(1);
#if __SIZEOF_POINTER__ > 4
    cur = GUEST_GET(queue->allocList.next, ALLink *);
#else
#line 109
    cur = queue->allocList.next;
#endif
#line 110
    if (cur != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(cur->next, ALLink *);
#else
#line 112
            next = cur->next;
#endif
#line 113
            alUnlink(cur);
            alLink(cur, previousNode);
            cur = next;
        } while (cur != 0);
    }
    osSetIntMask(saved);
}


void alEvtqFlushType(ALEventQueue *previousNode, s16 eventType) {
    s32 saved;
    char *cur;
    char *next;

    saved = osSetIntMask(1);
#if __SIZEOF_POINTER__ > 4
    cur = GUEST_GET(((ALEventQueue *)previousNode)->allocList.next, char *);
#else
#line 128
    cur = ((ALEventQueue *)previousNode)->allocList.next;
#endif
#line 129
    if (cur != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(((ALEventListItem *)cur)->node.next, char *);
#else
#line 131
            next = ((ALEventListItem *)cur)->node.next;
#endif
#line 132
            if (((ALEventListItem *)cur)->evt.type == eventType) {
                if (next != 0) {
                    ((ALEventListItem *)next)->delta = ((ALEventListItem *)next)->delta + ((ALEventListItem *)cur)->delta;
                }
                alUnlink(cur);
                alLink(cur, previousNode);
            }
            cur = next;
        } while (cur != 0);
    }
    osSetIntMask(saved);
}

