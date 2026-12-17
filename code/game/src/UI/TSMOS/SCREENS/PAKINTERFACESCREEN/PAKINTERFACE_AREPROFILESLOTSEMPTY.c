#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "FRONTEND/PAKINTERFACE_AREPROFILESLOTSEMPTY.H"

/* Returns 1 when all four of a player's 400-byte entries in the game g_pakProfileScreenState have state byte -1 at
   0x7D, stopping with 0 at the first in use. */





int PAKInterface_AreProfileSlotsEmpty(int player) {
    int result;
    int i;

    result = 1;
    for (i = 0; i < 4 && result == 1; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].records[i].player != -1) {
#else
#line 18
        if (g_pakProfileScreenState->players[player].records[i].player != -1) {
#endif
            result = 0;
        }
    }
    return result;
}
