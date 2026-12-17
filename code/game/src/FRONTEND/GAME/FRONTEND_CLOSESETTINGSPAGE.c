#include "include_asm.h"
#if defined(VERSION_DE)
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"
/* German Menu_DestroyOptionsPage: releases the object g_optionsPage holds through Cache_FreeMemory, clears
   g_optionsPage, reloads the default language strings and returns zero. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 8
extern void *g_optionsPage;
#endif
extern void Node_LoadLanguageStringsIfAny(s32);
s32 Frontend_CloseSettingsPage(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_optionsPage, void *));
#else
#line 11
    Cache_FreeMemory(g_optionsPage);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsPage, 0);
#else
#line 12
    g_optionsPage = 0;
#endif
    Node_LoadLanguageStringsIfAny(0);
    return 0;
}
#endif
