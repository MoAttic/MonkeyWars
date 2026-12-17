#ifndef MENU_TEAM_TEAM_VIEW_UPDATE_CALLBACK_H
#define MENU_TEAM_TEAM_VIEW_UPDATE_CALLBACK_H
#include "TYPES.H"
struct CBarrel_t;
#if __SIZEOF_POINTER__ > 4
extern void TeamSelect_DrawWeaponWheel(struct CBarrel_t *menu, void *unusedArgument, void *viewPlayer);
#else
extern void TeamSelect_DrawWeaponWheel(struct CBarrel_t *menu, s32 unusedArgument, s32 viewPlayer);
#endif
#endif
