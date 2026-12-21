#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_LOADLINKEDPLAYERPROFILE.H"

/* Fills g_localPlayerProfiles[linkIndex] from the link of that index. A claimed link (player not -1) copies the owning
   player's slot of that entry into the 400 byte record and marks the record's slot byte with the entry. The record's
   place byte is always stamped with the link's player. */

enum { PROFILE_BYTES = 400, LINK_FREE = -1 };

extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])

void PAKInterface_LoadLinkedPlayerProfile(s32 linkIndex) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    const s32 place = menu->links[linkIndex].player;
    const s32 owner = menu->links[linkIndex].entry;
    char *record = &g_localPlayerProfiles[linkIndex * (long)PROFILE_BYTES];

    if (place != LINK_FREE) {
        XPlus_CopyBytes(record, menu->players[place].slots[owner], PROFILE_BYTES);
        ((struct LinkedProfileOwnerRecord *)record)->slot = (s8)owner;
    }
    ((struct LinkedProfileOwnerRecord *)record)->place = (s8)place;
}
