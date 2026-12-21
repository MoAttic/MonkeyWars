#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Releases the object g_pauseMenuState holds through Cache_FreeMemory, clears g_pauseMenuState, calls
   Tsmos_SetModeOneFlag with 2 and Control_RestoreControllerSetup_FrontendDestroypausemenu, and returns zero. */
extern uintptr_t g_pauseMenuState;
#line 8

extern void Control_RestoreControllerSetup(void);

s32 Frontend_DestroyPauseMenu(void) {
    Cache_FreeMemory(((void *)(uintptr_t)(g_pauseMenuState)));
    g_pauseMenuState = 0;
#line 14
    Tsmos_SetModeOneFlag(2);
    Control_RestoreControllerSetup();
    return 0;
}
