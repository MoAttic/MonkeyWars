#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_COUNTACTIVEPLAYERPANELS.H"

/* Counts how many of the four panels of the block g_pakProfileScreenState points to have a state other than 0. */

enum { PANEL_COUNT = 4, LINK_COUNT = 4, PROFILE_BYTES = 400, LINK_FREE = -1 };

s32 PAKInterface_CountActivePlayerPanels(void) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    s32 count = 0;
    s32 i;

    for (i = 0; i < PANEL_COUNT; i++) {
        if (menu->players[i].state != 0) {
            count++;
        }
    }
    return count;
}

typedef struct { char pad[12]; s8 profileEntryIndex, linkedPlayerIndex; char rest[386]; } MatchProfile58;
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, MatchProfile58 [])

/* Fills the four local profiles from the four links. A claimed link copies the owning player's slot of its entry and
   marks the profile with the entry. A free link only stamps the profile with the link's player (-1). */
void PAKInterface_LoadAllLinkedProfiles(void) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    s32 i;

    for (i = 0; i < LINK_COUNT; i++) {
        const s32 player = menu->links[i].player;
        const s32 entry = menu->links[i].entry;
        MatchProfile58 *dst = &g_localPlayerProfiles[i];
        if (player != LINK_FREE) {
            XPlus_CopyBytes(dst, menu->players[player].slots[entry], PROFILE_BYTES);
            dst->profileEntryIndex = (s8)entry;
        } else {
            dst->linkedPlayerIndex = (s8)player;
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_PAKINTERFACESCREEN_PAKINTERFACE_LOADALLLINKEDPROFILES_C.H")
#include "../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_PAKINTERFACESCREEN_PAKINTERFACE_LOADALLLINKEDPROFILES_C.H"
#endif
#endif
/* end of guest layout checks */
