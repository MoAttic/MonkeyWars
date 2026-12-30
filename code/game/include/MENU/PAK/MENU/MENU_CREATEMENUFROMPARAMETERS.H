#ifndef MENU_PAK_MENU_MENU_CREATEMENUFROMPARAMETERS_H
#define MENU_PAK_MENU_MENU_CREATEMENUFROMPARAMETERS_H
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/SESSION_STATE.H"
#include "COMMON/TEXTLAYERMETRICS.H"

int Menu_CountLineChars(MenuBuildEntry *item);
void *Menu_CreateMenuFromParameters(MessageList *owner, MenuBuildState *params);
PreviewWidget *Menu_SelectPreviewModel(MenuBuildEntry *widget, int selection, int kind);
#endif
