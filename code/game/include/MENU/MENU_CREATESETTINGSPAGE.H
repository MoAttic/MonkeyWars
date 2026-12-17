#ifndef MENU_MENU_CREATESETTINGSPAGE_H
#define MENU_MENU_CREATESETTINGSPAGE_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_settingsPagePrimaryLocalizedLabels[1];
#else
#line 4
extern u8*g_settingsPagePrimaryLocalizedLabels[1];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_settingsPageSecondaryLocalizedLabels;
#else
#line 5
extern u8*g_settingsPageSecondaryLocalizedLabels;
#endif
#endif
