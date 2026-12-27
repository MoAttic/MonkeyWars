#ifndef MENU_BUILD_DIALOGS_H
#define MENU_BUILD_DIALOGS_H
#include "MENU/BUILD/NATIVE.H"
/* Room for the line of a death dialog: the longest status line, "%s obliterated you.", around a fighter's name. */
enum { DEATH_CAPTION_SIZE = 64 };
/* The dialogs a match opens over a player who died. */
extern MenuBuildDefinition g_playerDeathDialogSlotFirst;
extern MenuBuildDefinition g_playerDeathDialogSlotSecond;
extern MenuBuildDefinition g_playerDeathDialogSlotThird;
extern MenuBuildDefinition g_playerDeathDialogSlotFourth;
extern MenuBuildDefinition g_playerRespawnCountDialog_de;
extern MenuBuildDefinition g_playerRespawnDialog;
#endif
