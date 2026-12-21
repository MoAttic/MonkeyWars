#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "TYPES.H"
#include "SELECT_EVENTS.H"
#include "SCENE/CACHE_FREEMEMORY.H"

#if !(defined(VERSION_US))
/* Releases the object g_characterSelectionMenu holds through Cache_FreeMemory, clears g_characterSelectionMenu, calls
   Tsmos_ActivateControllerState and Tsmos_SetModeOneFlag with 2, and returns zero. */
extern void *g_characterSelectionMenu;
extern void Tsmos_ActivateControllerState(void);


s32 Selection_DestroyCharacterSelectionMenu(void) {
    Cache_FreeMemory(((void *)(g_characterSelectionMenu)));
    ((g_characterSelectionMenu) = (0));
    Tsmos_ActivateControllerState();
    Tsmos_SetModeOneFlag(2);
    return 0;
}

/* Calls Tsmos_SetModeOneFlag with 1 and plays cue 3704 through Select_PlayCue, and returns zero. */


s32 Selection_ActivateCharacterSelectionMode(void) {
    Tsmos_SetModeOneFlag(1);
    Select_PlayCue(3704);
    return 0;
}
#endif
