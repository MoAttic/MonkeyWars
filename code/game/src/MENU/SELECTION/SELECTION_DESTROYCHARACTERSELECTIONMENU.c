#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"

#if !(defined(VERSION_US))
/* Releases the object g_characterSelectionMenu holds through Cache_FreeMemory, clears g_characterSelectionMenu, calls
   Tsmos_ActivateControllerState and Tsmos_SetModeOneFlag with 2, and returns zero. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_characterSelectionMenu;
#else
#line 9
extern void *g_characterSelectionMenu;
#endif
extern void Tsmos_ActivateControllerState(void);


s32 Selection_DestroyCharacterSelectionMenu(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_characterSelectionMenu, void *));
#else
#line 14
    Cache_FreeMemory(g_characterSelectionMenu);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_characterSelectionMenu, 0);
#else
#line 15
    g_characterSelectionMenu = 0;
#endif
    Tsmos_ActivateControllerState();
    Tsmos_SetModeOneFlag(2);
    return 0;
}

/* Calls Tsmos_SetModeOneFlag with 1 and SoundElement_PlayFlatSound with 0xE78, and returns zero. */


s32 Selection_ActivateCharacterSelectionMode(void) {
    Tsmos_SetModeOneFlag(1);
    SoundElement_PlayFlatSound(3704);
    return 0;
}
#endif
