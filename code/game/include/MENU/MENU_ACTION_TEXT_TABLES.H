#ifndef MENU_MENU_ACTION_TEXT_TABLES_H
#define MENU_MENU_ACTION_TEXT_TABLES_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakDefaultPreviewNameTexts_eu[], g_pakPreviewNameTexts_eu[];
#else
#line 4
extern char *g_pakDefaultPreviewNameTexts_eu[], *g_pakPreviewNameTexts_eu[];
#endif
extern char*g_localizedPakStatusLines[];
#endif
