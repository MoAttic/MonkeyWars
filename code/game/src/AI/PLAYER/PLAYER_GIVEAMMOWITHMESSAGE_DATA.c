#include <stdio.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "AI/PLAYER/PLAYER_GIVEAMMOWITHMESSAGE_DATA.H"

extern void Gsky_PostScaledScreenMessage(void *, void *, void *, f32);
#include "COMMON/MENU_MATCH_GLOBALS.H"




void Playerai_PostMessageHistoryEntry(void *player, u8 *message, f32 size) {
    s32 count;

    count = ((SharedPlayer *)player)->historyIndex + 1;
    ((SharedPlayer *)player)->historyIndex = count;
    if ((u32)count >= 5u) {
        ((SharedPlayer *)player)->historyIndex = 0;
    }
    if (snprintf((char *)((SharedPlayer *)player)->messageHistory[((SharedPlayer *)player)->historyIndex],
                 sizeof ((SharedPlayer *)player)->messageHistory[0], "%s", (const char *)message) < 0) {
        return;
    }
    void *messageCamera = ((SharedPlayer *)player)->view;
    if (messageCamera != 0) {
        Gsky_PostScaledScreenMessage(g_gameSession.players, messageCamera,
                      ((SharedPlayer *)player)->messageHistory[((SharedPlayer *)player)->historyIndex],
                      size);
    }
}
