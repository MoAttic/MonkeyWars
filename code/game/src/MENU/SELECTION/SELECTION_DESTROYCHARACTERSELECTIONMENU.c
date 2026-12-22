#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "PORT/MENU_SEAM.H"
#include "TYPES.H"
#include "SELECT_EVENTS.H"
#include "SCENE/CACHE_FREEMEMORY.H"

extern void *g_characterSelectionMenu;

/* Releases the object g_characterSelectionMenu holds through Cache_FreeMemory, clears g_characterSelectionMenu, sets the
   frontend mode flag to 2, and returns zero. */
s32 Selection_DestroyCharacterSelectionMenu(void) {
    Cache_FreeMemory(((void *)(g_characterSelectionMenu)));
    ((g_characterSelectionMenu) = (0));
    G_FrontendSetModeOne(2);
    return 0;
}

/* Sets the frontend mode flag to 1 and plays cue 3704 through Select_PlayCue, and returns zero. */
s32 Selection_ActivateCharacterSelectionMode(void) {
    G_FrontendSetModeOne(1);
    Select_PlayCue(3704);
    return 0;
}
