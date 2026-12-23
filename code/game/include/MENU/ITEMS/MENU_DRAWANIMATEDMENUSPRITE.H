#ifndef MENU_ITEMS_MENU_DRAWANIMATEDMENUSPRITE_H
#define MENU_ITEMS_MENU_DRAWANIMATEDMENUSPRITE_H
#include "MENU/OBJECT1C8.H"
#include "MENU/MENU_BUILD_STATE.H"
extern void Menu_EnableMenuItemExtra(s16 *record, struct MenuItemVisibilityFlagView *object);
extern void Menu_InitMenuItemFromDescriptor(MenuBuildEntry *w, MenuBuildItem *d, char **arena, int id, void *arg);
extern void Menu_StepSpriteFrame(MenuBuildState *object);
extern s32 Menu_GetMirroredMenuFrame(MenuBuildState *object);
extern s32 Menu_GetMenuItemExtraSize(s16 *record);
#endif
