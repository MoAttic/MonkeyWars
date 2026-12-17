#ifndef MENU_LOCALIZED_GAME_OPTION_CHOICES_H
#define MENU_LOCALIZED_GAME_OPTION_CHOICES_H
#include "TYPES.H"
extern u8*g_optionsFirstListChoiceZeroLabels[];
extern u8*g_optionsFirstListChoiceOneLabels[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListChoiceZeroLabels[];
#else
#line 6
extern u8*g_optionsSecondListChoiceZeroLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListChoiceOneLabels[];
#else
#line 7
extern u8*g_optionsSecondListChoiceOneLabels[];
#endif
#endif
