#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Releases the object g_pauseMenuState holds through Cache_FreeMemory, clears g_pauseMenuState, calls
   Tsmos_SetModeOneFlag with 2 and Control_RestoreControllerSetup_FrontendDestroypausemenu, and returns zero. */
#if __SIZEOF_POINTER__ > 4
#include "PORT/GUEST_ADDRESS.H"
extern u32 g_pauseMenuState;
#else
#line 7
extern void *g_pauseMenuState;
#endif
#line 8

extern void Control_RestoreControllerSetup(void);

s32 Frontend_DestroyPauseMenu(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(n64c_guest_to_host(g_pauseMenuState, 20));
    g_pauseMenuState = 0;
#else
#line 12
    Cache_FreeMemory(g_pauseMenuState);
    g_pauseMenuState = 0;
#endif
#line 14
    Tsmos_SetModeOneFlag(2);
    Control_RestoreControllerSetup();
    return 0;
}
