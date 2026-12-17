#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "FRONTEND/PAKINTERFACE_REMOVEPLAYERPROFILELINK.H"

/* Releases the first of the four twelve-byte slots at 0x2DF8 of g_pakProfileScreenState whose id and value match
   the arguments, marking its id -1 and its state 2, and returns whether one was found. */




int PAKInterface_RemovePlayerProfileLink(int id, int value) {
    int found;
    int i;

    found = 0;
    for (i = 0; i < 4 && found == 0; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].player == id && GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].entry == value) {
#else
#line 17
        if (g_pakProfileScreenState->links[i].player == id && g_pakProfileScreenState->links[i].entry == value) {
#endif
            found = 1;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].player = -1;
#else
#line 19
            g_pakProfileScreenState->links[i].player = -1;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].state = 2;
#else
#line 20
            g_pakProfileScreenState->links[i].state = 2;
#endif
        }
    }
    return found;
}
