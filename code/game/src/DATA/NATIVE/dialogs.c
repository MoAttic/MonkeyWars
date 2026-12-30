#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "MENU/BUILD/DIALOGS.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "MULTI/MULTI_COMPLETEGAMEOVERDELAY.H"
#include "OVLGAME/MENU_HANDLESESSIONOPTIONPAGE.H"
#include <stddef.h>
/* The line of each death dialog. Player_FormatPlayerPartnerStatus writes it while the dialog is up. */
static char s_deathCaptionText[4][DEATH_CAPTION_SIZE];
static char *const s_deathCaptions[4] = {s_deathCaptionText[0], s_deathCaptionText[1], s_deathCaptionText[2],
                                         s_deathCaptionText[3]};
static MenuBuildItem g_playerDeathDialogSlotFirstItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&s_deathCaptions[0], Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, 0, 0, 0, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotFirst = {g_playerDeathDialogSlotFirstItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0, 0};

static MenuBuildItem g_playerDeathDialogSlotFourthItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&s_deathCaptions[1], Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, 0, 0, 0, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotFourth = {g_playerDeathDialogSlotFourthItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0, 0};

static MenuBuildItem g_playerDeathDialogSlotSecondItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&s_deathCaptions[2], Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, -20, 0, 236, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotSecond = {g_playerDeathDialogSlotSecondItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0, 0};

static MenuBuildItem g_playerDeathDialogSlotThirdItems[] = {
    {1, 0, 1342177280, 0, 0, 0, 0, 255, 1, 901, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 1025, 0, 40, 0, 0, 255, 1, (intptr_t)&s_deathCaptions[3], Menu_DrawMenuItemLabel, Player_FormatPlayerPartnerStatus, NULL, 0},
    {1, 0, 536936449, 0, 0, 0, 0, 0, 1, 301, Player_DrawPulsingMenuSprite, NULL, Player_RespawnItemPlayer, 0},
};
MenuBuildDefinition g_playerDeathDialogSlotThird = {g_playerDeathDialogSlotThirdItems, 3, 0, Player_ConfigurePlayerMenuFlags, NULL, Menu_DrawMenuEntries, Player_UpdatePlayerRespawnDelay, 2, 0, 0, 0, 0, 0};

static MenuBuildItem g_playerRespawnCountDialog_deItems[] = {
    {0, 0, 33, 0, 0, 0, 0, 255, 1, (intptr_t)&(const char *){"continue ?"}, Menu_DrawMenuItemLabel, NULL, NULL, 0},
    {0, 0, 65665, 0, 40, 0, 0, 255, 1, (intptr_t)&(const char *){"yes"}, Menu_DrawMenuItemLabel, NULL, Menu_ForwardRulesLock, 0},
    {0, 0, 65665, 0, 0, 0, 0, 255, 1, (intptr_t)&(const char *){"no"}, Menu_DrawMenuItemLabel, NULL, Menu_HandleSessionOptionPage, 0},
};
MenuBuildDefinition g_playerRespawnCountDialog_de = {g_playerRespawnCountDialog_deItems, 3, 0, NULL, NULL, Menu_DrawMenuEntries, NULL, 1, 0, 0, 0, 0, 0};

static MenuBuildItem g_playerRespawnDialogItems[] = {
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 100, Menu_DrawMenuOptionSprite, NULL, NULL, 0},
    {0, 0, 137, 0, 40, 0, 0, 0, 0, (intptr_t)&(const char *){""}, Menu_DrawMenuItemLabel, Multi_DecreaseGameOverTimer, NULL, 0},
};
MenuBuildDefinition g_playerRespawnDialog = {g_playerRespawnDialogItems, 2, 0, NULL, NULL, Menu_DrawMenuEntries, Multi_CompleteGameOverDelay, 1, 0, 0, 0, 0, 0};
