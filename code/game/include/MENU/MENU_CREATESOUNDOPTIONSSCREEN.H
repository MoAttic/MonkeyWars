#include "PORT/STORAGE_VIEW.H"
#ifndef MENU_MENU_CREATESOUNDOPTIONSSCREEN_H
#define MENU_MENU_CREATESOUNDOPTIONSSCREEN_H
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_soundOptionsScreen;
#else
#line 6
extern GUEST_PTR_FIELD(void *) g_soundOptionsScreen;
#define g_soundOptionsScreen STORAGE_VIEW(g_soundOptionsScreen, struct HudCue *)
#endif
extern s32 Menu_CreateSoundOptionsScreen(void);
#endif
