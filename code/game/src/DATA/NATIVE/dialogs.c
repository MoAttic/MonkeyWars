#include "MENU/BUILD/NATIVE.H"
#include <stddef.h>
extern void Initial_ResetPlayerGameOverTimer();
extern void Menu_DrawMenuEntries();
extern void Menu_DrawMenuItemLabel();
extern void Menu_DrawMenuOptionSprite();
extern s32 Menu_ForwardRulesLock();
extern s32 Menu_HandleSessionOptionPage();
extern s32 Multi_CompleteGameOverDelay();
extern s32 Multi_DecreaseGameOverTimer();
extern void Player_ConfigurePlayerMenuFlags();
extern void Player_DrawPulsingMenuSprite();
extern s32 Player_FormatPlayerPartnerStatus();
extern s32 Player_RespawnItemPlayer();
extern s32 Player_UpdatePlayerRespawnDelay();
static MenuBuildItem g_playerDeathDialogSlotFirstItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&(const char *){"one     :0000                "}, Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, 0, 0, 0, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotFirst = {g_playerDeathDialogSlotFirstItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0};

static MenuBuildItem g_playerDeathDialogSlotFourthItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&(const char *){"one     :0000                "}, Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, 0, 0, 0, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotFourth = {g_playerDeathDialogSlotFourthItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0};

static MenuBuildItem g_playerDeathDialogSlotSecondItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&(const char *){"one     :0000                "}, Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, -20, 0, 236, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotSecond = {g_playerDeathDialogSlotSecondItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0};

static MenuBuildItem g_playerDeathDialogSlotThirdItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&(const char *){"one     :0000                "}, Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, 0, 0, 0, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotThird = {g_playerDeathDialogSlotThirdItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0};

static MenuBuildItem g_playerRespawnCountDialog_deItems[] = {
    {0, 0, 33, 0, 0, 0, 0, 255, 1, (intptr_t)&(const char *){"continue ?"}, Menu_DrawMenuItemLabel, NULL, NULL, 0},
    {0, 0, 65665, 0, 40, 0, 0, 255, 1, (intptr_t)&(const char *){"yes"}, Menu_DrawMenuItemLabel, NULL, Menu_ForwardRulesLock, 0},
    {0, 0, 65665, 0, 0, 0, 0, 255, 1, (intptr_t)&(const char *){"no"}, Menu_DrawMenuItemLabel, NULL, Menu_HandleSessionOptionPage, 0},
};
MenuBuildDefinition g_playerRespawnCountDialog_de = {g_playerRespawnCountDialog_deItems, 3, 0, NULL, NULL, Menu_DrawMenuEntries, NULL, 1, 0, 0, 0, 0};

static MenuBuildItem g_playerRespawnDialogItems[] = {
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 100, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 137, 0, 40, 0, 0, 0, 0, (intptr_t)&(const char *){""}, Menu_DrawMenuItemLabel, Multi_DecreaseGameOverTimer, NULL, 0},
};
MenuBuildDefinition g_playerRespawnDialog = {g_playerRespawnDialogItems, 2, 0, Initial_ResetPlayerGameOverTimer, NULL, Menu_DrawMenuEntries, Multi_CompleteGameOverDelay, 1, 0, 0, 0, 0};
