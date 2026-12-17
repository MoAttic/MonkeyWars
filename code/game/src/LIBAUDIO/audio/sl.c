#include "LIBAUDIO/libaudio.h"

void alUnlink(ALLink *node) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(node->next)!= 0) {
#else
#line 4
    if (node->next != 0) {
#endif
#line 5
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->next, ALLink *)->prev = node->prev;
#else
#line 5
        node->next->prev = node->prev;
#endif
#line 6
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(node->prev)!= 0) {
#else
#line 7
    if (node->prev != 0) {
#endif
#line 8
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->prev, ALLink *)->next = node->next;
#else
#line 8
        node->prev->next = node->next;
#endif
#line 9
    }
}

void alLink(ALLink *node, ALLink *previousNode) {
    ALLink *temp;

#if __SIZEOF_POINTER__ > 4
    temp = GUEST_GET(previousNode->next, ALLink *);
#else
#line 15
    temp = previousNode->next;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(node->prev, previousNode);
#else
#line 16
    node->prev = previousNode;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(node->next, temp);
#else
#line 17
    node->next = temp;
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
    temp = GUEST_GET(previousNode->next, ALLink *);
#else
#line 18
    temp = previousNode->next;
#endif
#line 19
    if (temp != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(temp->prev, node);
#else
#line 20
        temp->prev = node;
#endif
#line 21
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(previousNode->next, node);
#else
#line 22
    previousNode->next = node;
#endif
#line 23
}



void alInit(ALGlobals *audioGlobals, ALSynConfig *config) {
    void **p;

    p = (void **)&g_audioGlobals;
    if (*p == 0) {
        *p = audioGlobals;
        alSynNew(&audioGlobals->drvr, config);
    }
}


void alClose(ALGlobals *audioGlobals) {
    void **p;

    p = (void **)&g_audioGlobals;
    if (*p != 0) {
        alSynDelete(audioGlobals);
        *p = 0;
    }
}
