#ifndef FRONTEND_PAKMENU_H
#define FRONTEND_PAKMENU_H
#include "COMMON/NAME.H"
/* The pak and name-entry menu block, allocated from Scene memory while the menu runs. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileScreenState;
#else
#line 5
extern struct PakMenuController *g_pakProfileScreenState;
#endif
#endif
