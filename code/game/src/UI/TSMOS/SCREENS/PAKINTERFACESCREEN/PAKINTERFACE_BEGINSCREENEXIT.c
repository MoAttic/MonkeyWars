#include "include_asm.h"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/PAKINTERFACE_BEGINSCREENEXIT.H"
#include "FRONTEND/PAKINTERFACE_RETURNWITHOUTACTION.H"

/* 8042E080_15.CPP */
/* Enters the selected menu state and resolves the default destination from the game mode. */

extern void Tsmos_DeactivateControllerState(void);
void PAKInterface_BeginScreenExit(s32 focusEntry) {
    s32 unusedExitResult;

    Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready = 5;
#else
#line 18
    g_pakProfileScreenState->ready = 5;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer = 4;
#else
#line 19
    g_pakProfileScreenState->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus = focusEntry;
#else
#line 20
    g_pakProfileScreenState->focus = focusEntry;
#endif
    if (focusEntry == -2) {
        switch(g_gameSettings.controllerMode) {
#if __SIZEOF_POINTER__ > 4
        case 0:GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus=7;break;
#else
#line 23
        case 0:g_pakProfileScreenState->focus=7;break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 2:GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus=7;break;
#else
#line 24
        case 2:g_pakProfileScreenState->focus=7;break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 1:GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus=9;break;
#else
#line 25
        case 1:g_pakProfileScreenState->focus=9;break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 3:GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus=7;break;
#else
#line 26
        case 3:g_pakProfileScreenState->focus=7;break;
#endif
#if __SIZEOF_POINTER__ > 4
        case 4:GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus=10;break;
#else
#line 27
        case 4:g_pakProfileScreenState->focus=10;break;
#endif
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

/* 8042E080_60.CPP */
/* Does nothing. Nothing in the cartridge image calls it or stores its address as a word. */
void PAKInterface_ReturnWithoutAction(void) {
}
