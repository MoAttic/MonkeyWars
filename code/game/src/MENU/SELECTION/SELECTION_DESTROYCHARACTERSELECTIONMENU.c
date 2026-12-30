#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "PORT/MENU_SEAM.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "MENU/SELECTION/SELECTION_DESTROYCHARACTERSELECTIONMENU.H"

extern void *g_characterSelectionMenu;

/* Releases the object g_characterSelectionMenu holds through Cache_FreeMemory, clears g_characterSelectionMenu, sets the
   frontend mode flag to 2, and returns zero. */
s32 Selection_DestroyCharacterSelectionMenu(void) {
    Cache_FreeMemory(((void *)(g_characterSelectionMenu)));
    ((g_characterSelectionMenu) = (0));
    G_FrontendSetModeOne(2);
    return 0;
}
