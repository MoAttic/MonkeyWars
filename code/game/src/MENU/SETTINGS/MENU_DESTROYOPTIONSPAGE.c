#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"

#if !(defined(VERSION_DE) || defined(VERSION_EU_X))
/* Releases the object g_optionsPage holds through Cache_FreeMemory, clears g_optionsPage and returns zero. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 7
extern void *g_optionsPage;
#endif

s32 Menu_DestroyOptionsPage(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_optionsPage, void *));
#else
#line 10
    Cache_FreeMemory(g_optionsPage);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsPage, 0);
#else
#line 11
    g_optionsPage = 0;
#endif
    return 0;
}
#endif
