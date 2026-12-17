#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "COMMON/LONE/RESIDENT_CHOICE_SCREEN.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Releases the object g_residentChoiceScreen holds through Cache_FreeMemory, clears g_residentChoiceScreen, calls Tsmos_SetModeOneFlag with 2
   and returns zero. */


s32 Frontend_FreePage67Screen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_residentChoiceScreen, void *));
#else
#line 11
    Cache_FreeMemory(g_residentChoiceScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_residentChoiceScreen, 0);
#else
#line 12
    g_residentChoiceScreen = 0;
#endif
    Tsmos_SetModeOneFlag(2);
    return 0;
}
