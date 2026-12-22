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
#endif
