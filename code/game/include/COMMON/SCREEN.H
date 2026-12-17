#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_SCREEN_H
#define COMMON_SCREEN_H
#include "TYPES.H"
#include "COMMON/NUMBERPADSCREEN.H"

/* After MarkMenuEventHandled, opens screen g_extraOptionsScreen through Menu_ShowExtraOptionsPanel while its word at 0x34 is
   zero; otherwise handles the menu message Menu_GetFocusedElementId reports: 0x3AC closes the screen's first
   word through SmpSlider_SetTransitionMode with 2 and calls Menu_ApplyExtraOptionFlags, and 0x3B6 calls Menu_OpenOptionsKeypad.
   Returns zero. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_extraOptionsScreen;
#else
#line 11
extern GUEST_PTR_FIELD(void *) g_extraOptionsScreen;
#define g_extraOptionsScreen STORAGE_VIEW(g_extraOptionsScreen, struct NumberPadScreen *)
#endif
extern void MarkMenuEventHandled(void);
extern short Menu_GetFocusedElementId(void);
extern void Menu_ShowExtraOptionsPanel(void);
extern void SmpSlider_SetTransitionMode(struct SliderTransitionView *object, s32 mode);
extern void Menu_ApplyExtraOptionFlags(void);
extern void Menu_OpenOptionsKeypad(void);
#endif
