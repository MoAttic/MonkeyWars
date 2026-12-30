#include "COMMON/LEVEL_ACTOR.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ACTORRECAT260.H"
#include "TYPES.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "OVLGAME/MENU_HANDLESESSIONOPTIONPAGE.H"

/* 8043D54C_2.CPP */
#if defined(VERSION_US_REV1)
s32 Menu_ForwardRulesLock(MenuBuildEntry *unusedEntry, MenuBuildState *menu, struct MessageList *unusedList) {
    (void)unusedEntry;
    (void)unusedList;
    Player_PlacePlayerForRound(menu->selectionPlayer);
    return 1;
}
#endif

/* 8043D54C_3.CPP */
#if !(defined(VERSION_EU))
/* Calls Match_ResetMatchControllerState on g_gameSession when g_sessionOptionResetMode is one, otherwise clears the word at offset
   0x5D0 of the owner at offset 0x1C of the second argument. Returns one. */

#include "COMMON/GAME_SESSION.H"
extern void Match_ResetMatchControllerState(void *);

s32 Menu_HandleSessionOptionPage(MenuBuildEntry *unusedEntry, MenuBuildState *menu, struct MessageList *unusedList) {
    (void)unusedEntry;
    (void)unusedList;
    if (g_sessionOptionResetMode == 1) {
        Match_ResetMatchControllerState(&g_gameSession);
    } else {
        menu->selectionPlayer->controlKind = 0;
    }
    return 1;
}
#endif

#if defined(VERSION_US_REV1)
unsigned int func_8043DB04_de_padding_1ABD2C[1] = {
    0x0810FB52,
};
#endif
