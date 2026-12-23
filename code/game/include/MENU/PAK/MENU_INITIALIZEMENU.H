#ifndef MENU_PAK_MENU_INITIALIZEMENU_H
#define MENU_PAK_MENU_INITIALIZEMENU_H
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/SESSION_STATE.H"
#include "COMMON/TEXTLAYERMETRICS.H"
struct ControllerProfile;
extern void Menu_InitializeMenu(MenuBuildState *, void **, MenuBuildDefinition *, intptr_t, intptr_t, struct ControllerProfile *, intptr_t, MessageList *);
#endif
