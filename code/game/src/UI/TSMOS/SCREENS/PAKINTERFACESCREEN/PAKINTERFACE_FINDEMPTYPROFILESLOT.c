#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "FRONTEND/PAKINTERFACE_FINDEMPTYPROFILESLOT.H"

/* Returns the index of the first of a player's four 400-byte entries in the game g_pakProfileScreenState whose
   state byte at 0x7D is -1, or -1 when all are in use. */





int PAKInterface_FindEmptyProfileSlot(int player) {
    int result;
    int i;

    result = -1;
    for (i = 0; i < 4 && result == -1; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].records[i].player == -1) {
#else
#line 18
        if (g_pakProfileScreenState->players[player].records[i].player == -1) {
#endif
            result = i;
        }
    }
    return result;
}
