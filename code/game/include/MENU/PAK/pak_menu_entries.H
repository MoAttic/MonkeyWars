#ifndef MENU_PAK_PAK_MENU_ENTRIES_H
#define MENU_PAK_PAK_MENU_ENTRIES_H
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "COMMON/SESSION_STATE.H"
#include "MENU/MENU_BUILD_STATE.H"
extern s32 Menu_UpdateMenuEntries(MenuBuildState *menu, MessageList *list);
extern MenuListCallback Menu_DrawMenuEntries;
extern MenuEntryDrawCallback Menu_DrawMenuItemLabel;
extern MenuEntryDrawCallback Menu_DrawLocalizedMenuItemText;
extern MenuEntryDrawCallback Menu_DrawMenuCharacter;
extern MenuEntryDrawCallback Menu_DrawDynamicMenuText;
extern MenuEntryDrawCallback Menu_DrawMenuOptionSprite;
extern MenuEntryDrawCallback Menu_DrawLayeredMenuText;
extern MenuEntryDrawCallback Menu_DrawMenuModel;
extern void Menu_MeasureMenuText(MenuBuildEntry *text, CItemInfo *metrics);
extern void Menu_DrawStyledMenuText(MenuBuildEntry *entry, CItemInfo *placed, CItemInfo *bounds, MenuBuildState *menu,
                                    void *text, s32 forceTileMode);

#include "TYPES.H"
void Menu_DrawMenuPanel(MenuBuildState *menu, MenuBuildEntry *text, s32 relative);
void Menu_MoveMenuCursor(MenuBuildState *menu, u8 dir);
#endif
