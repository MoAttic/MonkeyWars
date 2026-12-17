#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Releases the object g_pauseTimedMenu holds through Cache_FreeMemory, clears g_pauseTimedMenu, calls Tsmos_SetModeOneFlag with 2
   and returns zero. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pauseTimedMenu;
#else
#line 7
extern void *g_pauseTimedMenu;
#endif


s32 Timed_DestroyPauseConfirmation(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_pauseTimedMenu, void *));
#else
#line 11
    Cache_FreeMemory(g_pauseTimedMenu);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pauseTimedMenu, 0);
#else
#line 12
    g_pauseTimedMenu = 0;
#endif
    Tsmos_SetModeOneFlag(2);
    return 0;
}
