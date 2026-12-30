#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "CAMERA/GSKY/GSKY_FINDSCREENMESSAGE.H"





void *Gsky_FindScreenMessage(void *messageId) {
    SharedPlayer *node = ((void *)(g_transientPlayerList));
    if (node != 0) {
        do {
            if (((void *)(node->view)) == messageId) {
#line 14
                return node;
            }
            node = ((SharedPlayer *)(node->next));
#line 17
        } while (node != 0);
    }
    return 0;
}
