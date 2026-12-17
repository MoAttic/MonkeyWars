#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_COUNTACTIVEPLAYERPANELS.H"

/* Counts how many of the four 2920-byte entries g_pakProfileScreenState points to have a non-zero word at
   offset 0x58. */



s32 PAKInterface_CountActivePlayerPanels(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].state != 0) {
#else
#line 19
        if (g_pakProfileScreenState->players[i].state != 0) {
#endif
            count++;
        }
    }
    return count;
}

typedef struct { char pad[12]; s8 profileEntryIndex, linkedPlayerIndex; char rest[386]; } MatchProfile58;
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, MatchProfile58 [])

void PAKInterface_LoadAllLinkedProfiles(void) {
    s32 i = 0; s32 none = -1;
    do {
#if __SIZEOF_POINTER__ > 4
        s32 player = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].player;
#else
#line 32
        s32 player = g_pakProfileScreenState->links[i].player;
#endif
#if __SIZEOF_POINTER__ > 4
        s32 entry = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].entry;
#else
#line 33
        s32 entry = g_pakProfileScreenState->links[i].entry;
#endif
        MatchProfile58 *dst = &g_localPlayerProfiles[i];
#if __SIZEOF_POINTER__ > 4
        if (player != none) { XPlus_CopyBytes(dst, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].slots[entry], 400); dst->profileEntryIndex = entry; }
#else
#line 35
        if (player != none) { XPlus_CopyBytes(dst, g_pakProfileScreenState->players[player].slots[entry], 400); dst->profileEntryIndex = entry; }
#endif
        else { dst->linkedPlayerIndex = player; }
        i++;
    } while (i < 4);
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_PAKINTERFACESCREEN_PAKINTERFACE_LOADALLLINKEDPROFILES_C.H")
#include "../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_PAKINTERFACESCREEN_PAKINTERFACE_LOADALLLINKEDPROFILES_C.H"
#endif
#endif
/* end of guest layout checks */
