#ifndef MENU_MISC_CMENUPROFILE_OPENTIMEDPLAYERDIALOG_H
#define MENU_MISC_CMENUPROFILE_OPENTIMEDPLAYERDIALOG_H
#include "MENU/PLAYERSETTINGS.H"
#include "MENU/MENU_BUILD_STATE.H"
extern s32 CMenuProfile_OpenTimedPlayerDialog(void *unused0, MenuBuildState *menuContext);
extern void CMenuProfile_EnableControllerPakAndClearState(MenuBuildState *pakMenu);
extern void CMenuProfile_EnableOwnerControllerPak(MenuBuildState *menuOwner);
extern s32 CMenuProfile_HasProfileRoundProgress(void);
#endif
