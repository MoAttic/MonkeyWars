#include "COMMON/LEVEL_ACTOR.H"
#include <stdint.h>
#include "MENU/PLAYERSETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/CMENUPROFILE_OPENTIMEDPLAYERDIALOG.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "MENU/MISC/CMENUPROFILE_OPENTIMEDPLAYERDIALOG.H"
#include "COMMON/GAME_SESSION.H"

extern int Menu_AdjustValue(MenuBuildState *menu, int value, s32 step, s32 minimum, s32 maximum, s32 wrap);

extern void Menu_AllocateMenu(void *owner, void *params, void *list);

/* Points modeLabel's label field at g_profileModeZeroLabel or g_profileModeOneLabel when the mode byte at 0x7B of the owner's record is 0 or 1, and returns 0. */











/* Forwards pakMenu->widget->controllerPort to Control_EnableControllerPak_CmenuprofileOpentimedplayerdialog and clears g_pakPlayerMessagePending. */



extern s32 g_pakPlayerMessagePending;

extern void Control_EnableControllerPak(s32 kind);

/* Returns whether any of the words at offsets 0x28, 0x1C and 0x20 of g_matchRoundCounters is set. */



/* Restarts a round for the player passed in menuContext: clears the world timer flag g_pakPlayerMessagePending via
   Timer_ClearTimerFlag, then reallocates a
   fresh scoreboard entry via Menu_OpenDialog using menuContext's fields at 0x1C and 0x20, and always
   reports success. */


extern s32 g_pakProfileActionDialogResource;


void *Menu_OpenDialog(void *owner, void *list, intptr_t b, intptr_t c, intptr_t d);

/** Runs a target's animation/state transition through Menu_AdjustValue and stores the new state. */
s32 CMenuProfile_ToggleProfileMode(void *menuItem, MenuBuildState *menuContext) {
    Shared_PlayerSettingsRecord *profileOptions;

    if (menuContext->selectionPlayer == NULL || menuContext->selectionPlayer->record == NULL) {
        return 0;
    }
    profileOptions = menuContext->selectionPlayer->record;
#line 56
    profileOptions->profileMode = (s8)Menu_AdjustValue(menuContext, profileOptions->profileMode, 1, 0, 1, 1);
    return 0;
}

/** Forwards menuOwner through and menuContext as the first parameter, adding the g_profilePrimaryMenuResource record. */
s32 CMenuProfile_OpenPrimaryProfileMenu(void *unused0, void *menuOwner, void *menuContext) {
    Menu_AllocateMenu(menuContext, menuOwner, &g_profilePrimaryMenuResource);
    return 1;
}

/* Forwards menuOwner through and menuContext as the first parameter, adding the g_profileSecondaryMenuResource record. */
s32 CMenuProfile_OpenSecondaryProfileMenu(void *unused0, void *menuOwner, void *menuContext) {
    Menu_AllocateMenu(menuContext, menuOwner, &g_profileSecondaryMenuResource);
    return 1;
}

s32 CMenuProfile_UpdateProfileModeLabel(MenuBuildEntry *modeLabel, MenuBuildState *menu) {
    if (menu->selectionPlayer == NULL || menu->selectionPlayer->record == NULL) {
        return 0;
    }
    switch (menu->selectionPlayer->record->profileMode) {
#line 79
    case 0:
        modeLabel->resource = (intptr_t)&g_profileModeZeroLabel;
#line 81
        break;
    case 1:
        modeLabel->resource = (intptr_t)&g_profileModeOneLabel;
#line 84
        break;
    default:
        break;
    }
    return 0;
}

/* Enables the pak of the menu's pad, when the menu has one on one of the four ports. */
static void CMenuProfile_EnableMenuPak(const MenuBuildState *menu) {
    enum { PAK_PORTS = 4 };

    if (menu->input != NULL && menu->input->port >= 0 && menu->input->port < PAK_PORTS) {
        Control_EnableControllerPak(menu->input->port);
    }
}

/** Forwards the pointed-to inner byte field on to Control_EnableControllerPak_CmenuprofileOpentimedplayerdialog. */
void CMenuProfile_EnableOwnerControllerPak(MenuBuildState *menuOwner) {
    CMenuProfile_EnableMenuPak(menuOwner);
#line 92
}

void CMenuProfile_EnableControllerPakAndClearState(MenuBuildState *pakMenu) {
    CMenuProfile_EnableMenuPak(pakMenu);
#line 96
    g_pakPlayerMessagePending = 0;
}

s32 CMenuProfile_HasProfileRoundProgress(void) {
    CGameStatus *state = &g_gameSettings.counters;

    return state->round != 0 || state->elapsed != 0 || state->state != 0;
}

s32 CMenuProfile_OpenTimedPlayerDialog(void *unused0, MenuBuildState *menuContext) {
    Menu_OpenDialog(&g_gameSession.match.messages, &g_pakProfileActionDialogResource, (intptr_t)menuContext->selectionPlayer, (intptr_t)menuContext->input, 0);
    return 1;
}

/** Return 0. */
s32 CMenuProfile_ProfileModeReturnZero(void) {
    return 0;
}
