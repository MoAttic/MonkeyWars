#include <stdio.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"

extern void Gsky_PostScaledScreenMessage(void *, void *, void *, f32);
#include "COMMON/MENU_MATCH_GLOBALS.H"




void Playerai_PostMessageHistoryEntry(void *player, u8 *message, f32 size) {
    s32 count;
    s32 messageCameraAddress;

    count = ((SharedPlayer *)player)->historyIndex + 1;
    ((SharedPlayer *)player)->historyIndex = count;
    if (count == 5) {
        ((SharedPlayer *)player)->historyIndex = 0;
    }
    snprintf((char *)((SharedPlayer *)player)->messageHistory[((SharedPlayer *)player)->historyIndex],
             sizeof ((SharedPlayer *)player)->messageHistory[0], "%s", (const char *)message);
    messageCameraAddress = ((s32)((uintptr_t)(((SharedPlayer *)player)->view)));
#line 23
    if (messageCameraAddress != 0) {
        Gsky_PostScaledScreenMessage(&g_frontendScreenStatus, ((void *)(messageCameraAddress)),
                      ((SharedPlayer *)player)->messageHistory[((SharedPlayer *)player)->historyIndex],
                      size);
    }
}
