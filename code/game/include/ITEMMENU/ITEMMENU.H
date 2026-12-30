#ifndef ITEMMENU_ITEMMENU_H
#define ITEMMENU_ITEMMENU_H
#include "COMMON/OBJRECAT18V6.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
extern void ItemMenu_ResetEntries(CItemMenu *rec);
extern s32 ItemMenu_SetEntry(char *, s32, s32, s32, s32, f32, s32, void *, void *);
extern s32 ItemMenu_IsSelectedEntryActive(ToggleMenu *);
extern s32 ItemMenu_AdvanceSelection(ToggleMenu *menu, s32 backward);
extern void ItemMenu_ClearEntry(CItem *);
extern void ItemMenu_ToggleEntry(CItem *, CItemMenu *);
extern s32 ItemMenu_RestoreBootMemory(void);

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
void ItemMenu_DrawEntries(ToggleMenu *toggleMenu, SharedPlayer *player);
s32 ItemMenu_IsRestorableAddress(u32 address);
void ItemMenu_UpdateToggleMenu(ToggleMenu *toggleMenu, SharedPlayer *input);
#endif
