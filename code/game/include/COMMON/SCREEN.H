#ifndef COMMON_SCREEN_H
#define COMMON_SCREEN_H
#include "TYPES.H"
#include "COMMON/NUMBERPADSCREEN.H"

/* After MarkMenuEventHandled, opens screen g_extraOptionsScreen through Menu_ShowExtraOptionsPanel while its word at 0x34 is
   zero; otherwise handles the menu message Menu_GetFocusedElementId reports: 0x3AC calls
   Menu_ApplyExtraOptionFlags, and 0x3B6 calls Menu_OpenOptionsKeypad.
   Returns zero. */

extern void *g_extraOptionsScreen;
extern void MarkMenuEventHandled(void);
extern short Menu_GetFocusedElementId(void);
#endif
