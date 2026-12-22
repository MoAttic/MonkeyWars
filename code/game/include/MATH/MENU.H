#ifndef MATH_MENU_H
#define MATH_MENU_H
#include "TYPES.H"
#include "COMMON/CALLBACK.H"


extern s32 Menu_RouteElementEvent(s32 value, s32 event, s32 source, s32 active, s32 amount);

extern void Menu_GetScreenDrawOrigin(s32 *leftOut, s32 *topOut);
extern void Menu_SyncDrawViewportBounds(void);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
