#include "COMMON/ACTORRECAT260.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/RECORDRECATCV1.H"
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"

/* Updates display flags and activates the selected resource. */
s32 Player_GetPlayerIndex(void *, void *);

 /* extern */


 /* extern */

 /* extern */


extern s32 g_pakUseScannedChannel[];

/* Updates object display flags and selects the requested resource. */


s32 Player_GetPlayerIndex(void *, void *);

                               /* extern */

 /* const */
extern void Control_EnableControllerPak(s32 kind);
extern s32 g_pakPlayerMessagePending[];

enum { PAK_PORTS = 4 };

/* Sets and clears flag bits of one entry, when the menu has it: the death dialogs have only three entries. */
static void Player_SetPakEntryFlags(MenuBuildState *menu, s32 index, u32 set, u32 clear) {
    if (index < menu->count) {
        menu->entries[index].flags = (menu->entries[index].flags | set) & ~clear;
    }
}

static void Player_SetPakMenuEntries(MenuBuildState *menu) {
    Player_SetPakEntryFlags(menu, 14, 0x01800000u, 0);
    Player_SetPakEntryFlags(menu, 15, 0x01800000u, 0);
    Player_SetPakEntryFlags(menu, 11, 0, 0x01800000u);
    Player_SetPakEntryFlags(menu, 2, 0, 0x01800000u);
    Player_SetPakEntryFlags(menu, 13, 0, 0x01800000u);
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
        Player_SetPakEntryFlags(menu, 7, 0x01000000u, 0);
    } else {
        Player_SetPakEntryFlags(menu, 7, 0, 0x01000000u);
    }
}

void Player_ConfigureAndProbeControllerPak(MenuBuildState *menu) {
    void *player;
    s32 controllerIndex;
    Player_SetPakMenuEntries(menu);
    g_pakUseScannedChannel[0] = 0;
    g_pakPlayerMessagePending[0] = 0;
    controllerIndex = 0;
    player = menu->selectionPlayer;
    if (player != 0) {
        controllerIndex = Player_GetPlayerIndex(&g_gameSession.menu[0], player);
    }
    if (controllerIndex >= 0 && controllerIndex < PAK_PORTS) {
        Control_EnableControllerPak(controllerIndex);
        Note_ProbeStatus(controllerIndex);
    }
}

                          /* const */

void Player_ConfigureControllerPakMenu(MenuBuildState *menu) {
    void *player;
    s32 controllerIndex;

    player = menu->selectionPlayer;
    g_pakPlayerMessagePending[0] = 0;
    controllerIndex = 0;
    if (player != 0) {
        controllerIndex = Player_GetPlayerIndex(&g_gameSession.menu[0], player);
    }
    if (controllerIndex >= 0 && controllerIndex < PAK_PORTS) {
        Control_EnableControllerPak(controllerIndex);
    }
    Player_SetPakMenuEntries(menu);
}
