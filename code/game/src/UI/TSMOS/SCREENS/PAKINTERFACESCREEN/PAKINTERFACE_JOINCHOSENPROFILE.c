#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_JOINCHOSENPROFILE.H"
#include "FRONTEND/PAKINTERFACE_FINDEMPTYPLAYERLINK.H"

/* Places player p's chosen record into a free place. When the use flag of the chosen slot is 1 and one of the four links
   of the block g_pakProfileScreenState points to is free (player -1), the first free link is its place. The entry
   PAKInterface_FindEmptyPlayerLink returns, when it is not negative, records the place (player 0, entry the place,
   state 1). The chosen 400 byte slot is copied into that place of g_localPlayerProfiles, p becomes its owner, the
   player's sub state is cleared and the slot rows are relabelled for no player. It returns 1, or 0 when nothing was
   placed. */

enum { LINK_COUNT = 4, PROFILE_BYTES = 400, LINK_FREE = -1 };

extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, struct RecordPAKInterfaceReassignLocalProfiles [])
extern void PAKInterface_RelabelSlotRows(s32);

s32 PAKInterface_JoinChosenProfile(s32 player) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    struct PakProfilePanelState *panel = &menu->players[player];
    const s32 chosen = panel->chosen;
    struct RecordPAKInterfaceReassignLocalProfiles *record;
    s32 place = -1;
    s32 entry;
    s32 i;

    if (panel->used[chosen] != 1) {
        return 0;
    }
    for (i = 0; i < LINK_COUNT && place == -1; i++) {
        if (menu->links[i].player == LINK_FREE) {
            place = i;
        }
    }
    if (place < 0) {
        return 0;
    }
    entry = PAKInterface_FindEmptyPlayerLink();
    if (entry >= 0) {
        menu->links[entry].player = 0;
        menu->links[entry].entry = place;
        menu->links[entry].state = 1;
    }
    record = &g_localPlayerProfiles[place];
    XPlus_CopyBytes(record, panel->slots[chosen], PROFILE_BYTES);
    record->owner = (s8)player;
    panel->sub = 0;
    PAKInterface_RelabelSlotRows(-1);
    return 1;
}
