#include "include_asm.h"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/PAKINTERFACE_BEGINSCREENEXIT.H"
#include "FRONTEND/PAKINTERFACE_RETURNWITHOUTACTION.H"

/* Enters the exit state of the screen and, for the default destination (-2), picks the focus from the controller mode:
   mode 1 goes to 9, mode 4 to 10, and modes 0, 2 and 3 to 7. */

enum { EXIT_READY = 5, EXIT_TIMER = 4, DEFAULT_DESTINATION = -2 };

extern void Tsmos_DeactivateControllerState(void);
void PAKInterface_BeginScreenExit(s32 focusEntry) {
    struct PakMenuController *menu;

    Tsmos_DeactivateControllerState();
    menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    menu->ready = EXIT_READY;
    menu->timer = EXIT_TIMER;
    menu->focus = focusEntry;
    if (focusEntry == DEFAULT_DESTINATION) {
        switch (g_gameSettings.controllerMode) {
        case 0:
        case 2:
        case 3:
            menu->focus = 7;
            break;
        case 1:
            menu->focus = 9;
            break;
        case 4:
            menu->focus = 10;
            break;
        default:
            break;
        }
    }
}

#if defined(VERSION_US)
unsigned int k_PakinterfaceBeginscreenexitEncodedWords[1] = {
    0x5F444541,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_PakinterfaceBeginscreenexitEncodedWordsBlock2[1] = {
    0x0000003E,
};
#endif

#if defined(VERSION_EU)
unsigned int k_PakinterfaceBeginscreenexitEncodedWordsBlock3[1] = {
    0x8C180FE8,
};
#endif

#if defined(VERSION_DE)
unsigned int k_PakinterfaceBeginscreenexitEncodedWordsBlock1[1] = {
    0x004360AC,
};
#endif

/* Does nothing. Nothing in the cartridge image calls it or stores its address as a word. */
void PAKInterface_ReturnWithoutAction(void) {
}
