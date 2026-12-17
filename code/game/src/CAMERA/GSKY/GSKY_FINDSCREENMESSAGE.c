#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_transientPlayerList;
#else
#line 4
extern void *g_transientPlayerList;
#endif




void *Gsky_FindScreenMessage(void *messageId) {
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *node = GUEST_GET(g_transientPlayerList, void *);
#else
#line 10
    Shared_ActorView *node = g_transientPlayerList;
#endif
    if (node != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->message, void *) == messageId) {
#else
#line 13
            if ((void *)node->message == messageId) {
#endif
#line 14
                return node;
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, Shared_ActorView *);
#else
#line 16
            node = node->next;
#endif
#line 17
        } while (node != 0);
    }
    return 0;
}
