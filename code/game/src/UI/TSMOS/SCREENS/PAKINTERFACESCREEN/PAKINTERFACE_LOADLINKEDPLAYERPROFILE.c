#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_LOADLINKEDPLAYERPROFILE.H"

/* Copies the block's chosen 400-byte record for the place at slot linkIndex into g_localPlayerProfiles[linkIndex]: when
   the place is claimed (id != -1), copies the owning player's chosen slot into the record and marks
   the record's owned-slot byte, then always stamps the record's place-id byte. */







extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])




void PAKInterface_LoadLinkedPlayerProfile(s32 linkIndex) {
    char *record;
    s32 place;
    s32 owner;

#if __SIZEOF_POINTER__ > 4
    place = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[linkIndex].player;
#else
#line 27
    place = g_pakProfileScreenState->links[linkIndex].player;
#endif
#if __SIZEOF_POINTER__ > 4
    owner = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[linkIndex].entry;
#else
#line 28
    owner = g_pakProfileScreenState->links[linkIndex].entry;
#endif
    record = &g_localPlayerProfiles[linkIndex * 400];
    if (place != -1) {
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyBytes(record, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[place].slots[owner], 400);
#else
#line 31
        XPlus_CopyBytes(record, g_pakProfileScreenState->players[place].slots[owner], 400);
#endif
        ((struct LinkedProfileOwnerRecord *)record)->slot = (s8) owner;
    }
    ((struct LinkedProfileOwnerRecord *)record)->place = (s8) place;
}
