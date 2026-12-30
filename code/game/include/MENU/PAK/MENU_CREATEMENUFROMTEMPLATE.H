#include <stdint.h>
#ifndef MENU_PAK_MENU_CREATEMENUFROMTEMPLATE_H
#define MENU_PAK_MENU_CREATEMENUFROMTEMPLATE_H
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void *Menu_OpenDialog(void *owner, MenuBuildDefinition *list, intptr_t b, intptr_t c, intptr_t d);
extern s32 Menu_GetInnerMenuLock(MenuBuildState *outer);
extern float Menu_GetGlyphAdvance(int c, unsigned char next, float sx, float sy);
extern char *Menu_GetObjectDetailData(MenuBuildState *object);

#include "TYPES.H"
#include "COMMON/SESSION_STATE.H"
#include "MENU/BUILD/NATIVE.H"
s32 Menu_AdjustValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap);
void *Menu_AllocateMenu(MessageList *owner, MenuBuildState *params, MenuBuildDefinition *list);
void *Menu_CreateMenuFromTemplate(MessageList *owner, MenuBuildState *params, MenuBuildDefinition *list);
void Menu_DispatchMenuListCallback(MessageList *owner);
void Menu_InitMenuMessageList(void *object);
f32 Menu_MeasureLine(u8 *p, f32 sx, f32 sy);
s32 Menu_StepValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap);
s32 Menu_TryCreateMenu(void *first, void *second, void *third);
void Menu_UpdateDialogList(MessageList *list);
#endif
