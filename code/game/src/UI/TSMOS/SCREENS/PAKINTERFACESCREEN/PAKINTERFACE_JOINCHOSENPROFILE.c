#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_JOINCHOSENPROFILE.H"
#include "FRONTEND/PAKINTERFACE_FINDEMPTYPLAYERLINK.H"

/* Places player p's chosen record into a free place: when the flag word for the chosen slot (index
   at 0xAEC of the player's 2920-byte record at 0x58, flags from 0xAF0) is 1, it takes the first of
   the four 12-byte places at 0x2DF8 of the block g_pakProfileScreenState points to whose id is -1, records it in
   the entry PAKInterface_FindEmptyPlayerLink returns (id 0, value the place, word 8 set to 1), copies the chosen
   400-byte slot from 0x18 of the player's record into that place of g_localPlayerProfiles through
   XPlus_CopyBytes, marks p as its owner at 0xD, clears the player's word at 0x4 and relabels through
   PAKInterface_RelabelSlotRows_FrontendResetlinkedlocalprofile(-1), returning 1; otherwise it returns 0. */









extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, struct RecordPAKInterfaceReassignLocalProfiles [])
extern void PAKInterface_RelabelSlotRows(s32);

s32 PAKInterface_JoinChosenProfile(s32 player) {
    struct RecordPAKInterfaceReassignLocalProfiles *record;
    s32 chosen;
    s32 place;
    s32 found;
    s32 entry;
    s32 result;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    chosen = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].chosen;
#else
#line 36
    chosen = g_pakProfileScreenState->players[player].chosen;
#endif
    result = 0;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].used[chosen] == 1) {
#else
#line 38
    if (g_pakProfileScreenState->players[player].used[chosen] == 1) {
#endif
        found = -1;
        for (i = 0; i < 4 && found == -1; i++) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].player == -1) {
#else
#line 41
            if (g_pakProfileScreenState->links[i].player == -1) {
#endif
                found = i;
            }
        }
        place = found;
        if (place >= 0) {
            entry = PAKInterface_FindEmptyPlayerLink();
            if (entry >= 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[entry].player = 0;
#else
#line 49
                g_pakProfileScreenState->links[entry].player = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[entry].entry = place;
#else
#line 50
                g_pakProfileScreenState->links[entry].entry = place;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[entry].state = 1;
#else
#line 51
                g_pakProfileScreenState->links[entry].state = 1;
#endif
            }
            record = &g_localPlayerProfiles[found];
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyBytes(record, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].slots[chosen], 400);
#else
#line 54
            XPlus_CopyBytes(record, g_pakProfileScreenState->players[player].slots[chosen], 400);
#endif
            record->owner = player;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].sub = 0;
#else
#line 56
            g_pakProfileScreenState->players[player].sub = 0;
#endif
            place = -1;
            PAKInterface_RelabelSlotRows(place);
            result = 1;
        }
    }
    return result;
}
