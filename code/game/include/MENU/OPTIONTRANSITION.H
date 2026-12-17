#ifndef MENU_OPTIONTRANSITION_H
#define MENU_OPTIONTRANSITION_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsImageTransition;
#else
#line 4
extern s32*g_optionsImageTransition;
#endif
#endif
