#include <stdio.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"

extern void Gsky_PostScaledScreenMessage(void *, void *, void *, f32);
#include "COMMON/MENU_MATCH_GLOBALS.H"




void Playerai_PostMessageHistoryEntry(void *player, u8 *message, f32 size) {
    s32 count;
    s32 messageCameraAddress;

    count = ((Shared_ActorView *)player)->messageIndex + 1;
    ((Shared_ActorView *)player)->messageIndex = count;
    if (count == 5) {
        ((Shared_ActorView *)player)->messageIndex = 0;
    }
    snprintf((char *)((Shared_ActorView *)player)->messageHistory[((Shared_ActorView *)player)->messageIndex],
             sizeof ((Shared_ActorView *)player)->messageHistory[0], "%s", (const char *)message);
    messageCameraAddress = ((s32)((uintptr_t)(((Shared_ActorView *)player)->message)));
#line 23
    if (messageCameraAddress != 0) {
        Gsky_PostScaledScreenMessage(&g_frontendScreenStatus, ((void *)(messageCameraAddress)),
                      ((Shared_ActorView *)player)->messageHistory[((Shared_ActorView *)player)->messageIndex],
                      size);
    }
}
