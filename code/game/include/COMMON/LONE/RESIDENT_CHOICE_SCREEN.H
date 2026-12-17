#ifndef COMMON_LONE_RESIDENT_CHOICE_SCREEN_H
#define COMMON_LONE_RESIDENT_CHOICE_SCREEN_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_residentChoiceScreen;
#else
#line 4
extern void *g_residentChoiceScreen;
#endif
#endif
