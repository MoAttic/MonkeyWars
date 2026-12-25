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
void Player_ConfigureAndProbeControllerPak(MenuBuildState *menu) {
    void *player;
    s32 controllerIndex;
    MenuBuildEntry *entries = (MenuBuildEntry *)menu->entries;
    entries[14].flags |= 0x01800000u;
    entries[15].flags |= 0x01800000u;
    entries[11].flags &= 0xFE7FFFFFu;
    entries[2].flags &= 0xFE7FFFFFu;
    entries[13].flags &= 0xFE7FFFFFu;
    g_pakUseScannedChannel[0] = 0;
    g_pakPlayerMessagePending[0] = 0;
    controllerIndex = 0;
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
        entries[7].flags |= 0x01000000u;
    } else {
        entries[7].flags &= 0xFEFFFFFFu;
    }
    player = menu->selectionPlayer;
    if (player != 0) {
        controllerIndex = Player_GetPlayerIndex(&g_gameSession.menu[0], player);
    }
    Control_EnableControllerPak(controllerIndex);
    Note_ProbeStatus(controllerIndex);
}

                          /* const */

void Player_ConfigureControllerPakMenu(MenuBuildState *menu) {
    void *player;
    s32 controllerIndex;
    MenuBuildEntry *entries = (MenuBuildEntry *)menu->entries;

    player = menu->selectionPlayer;
    g_pakPlayerMessagePending[0] = 0;
    controllerIndex = 0;
    if (player != 0) {
        controllerIndex = Player_GetPlayerIndex(&g_gameSession.menu[0], player);
    }
    Control_EnableControllerPak(controllerIndex);
    entries[14].flags |= 0x01800000u;
    entries[15].flags |= 0x01800000u;
    entries[11].flags &= 0xFE7FFFFFu;
    entries[2].flags &= 0xFE7FFFFFu;
    entries[13].flags &= 0xFE7FFFFFu;
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
        entries[7].flags |= 0x01000000u;
        return;
    }
    entries[7].flags &= 0xFEFFFFFFu;
}
