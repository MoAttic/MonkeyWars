#ifndef MENU_OPTIONS_H
#define MENU_OPTIONS_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPrimaryLocalizedLabels[1];
#else
#line 4
extern u8*g_optionsPrimaryLocalizedLabels[1];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondaryLocalizedLabels;
#else
#line 5
extern u8*g_optionsSecondaryLocalizedLabels;
#endif
#endif
