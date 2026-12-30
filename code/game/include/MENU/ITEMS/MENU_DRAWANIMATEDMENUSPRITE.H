#ifndef MENU_ITEMS_MENU_DRAWANIMATEDMENUSPRITE_H
#define MENU_ITEMS_MENU_DRAWANIMATEDMENUSPRITE_H
#include "MENU/OBJECT1C8.H"
#include "MENU/MENU_BUILD_STATE.H"
extern void Menu_EnableMenuItemExtra(s16 *record, struct MenuCharacterPreviewState *object);
extern void Menu_InitMenuItemFromDescriptor(MenuBuildEntry *w, MenuBuildItem *d, char **arena, int id, void *arg);
extern void Menu_StepSpriteFrame(MenuBuildState *object);
extern s32 Menu_GetMirroredMenuFrame(MenuBuildState *object);
extern s32 Menu_GetMenuItemExtraSize(s16 *record);

#include "TYPES.H"
#include "COMMON/SESSION_STATE.H"
void Menu_ClearMenuItemList(MessageList *list);
void *Menu_GetListContext(s8 *member);
void *Menu_GetWidgetStyle(MenuBuildEntry *widget);
void Menu_MeasureMenuItemText(MenuBuildEntry *object, f32 scale);
void Menu_StartMenuPulse(MenuBuildState *object);
void Menu_StopMenuPulse(MenuBuildState *object);
#endif
