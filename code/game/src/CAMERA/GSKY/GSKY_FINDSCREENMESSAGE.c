#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/RUNTIME_GLOBALS.H"





void *Gsky_FindScreenMessage(void *messageId) {
    Shared_ActorView *node = ((void *)(g_transientPlayerList));
    if (node != 0) {
        do {
            if (((void *)(node->message)) == messageId) {
#line 14
                return node;
            }
            node = ((Shared_ActorView *)(node->next));
#line 17
        } while (node != 0);
    }
    return 0;
}
