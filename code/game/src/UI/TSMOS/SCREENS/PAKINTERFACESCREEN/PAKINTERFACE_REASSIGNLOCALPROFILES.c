#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_REASSIGNLOCALPROFILES.H"

/* Reorders the four 400 byte records of g_localPlayerProfiles by the players' choices. All four are copied to the save
   packet of the block g_pakProfileScreenState points to and then reset through Player_InitializeProfile. The record
   each player chose (its port, when not negative) is copied back into that player's place. Every record that nobody
   chose and whose player byte is not negative then goes into the first place whose owner byte is still negative. */

enum { PROFILE_COUNT = 4, PROFILE_BYTES = 400, PROFILE_TABLE_BYTES = 1600 };

extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, struct RecordPAKInterfaceReassignLocalProfiles [])
extern void Player_InitializeProfile(struct RecordPAKInterfaceReassignLocalProfiles *);

void PAKInterface_ReassignLocalProfiles(void) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    s32 chosenBy[PROFILE_COUNT] = {0, 0, 0, 0};
    s32 chosen;
    s32 i;
    s32 j;

    XPlus_CopyBytes(menu->packet.saved, g_localPlayerProfiles, PROFILE_TABLE_BYTES);
    for (i = 0; i < PROFILE_COUNT; i++) {
        Player_InitializeProfile(&g_localPlayerProfiles[i]);
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        chosen = menu->players[i].port;
        if (chosen >= 0) {
            XPlus_CopyBytes(&g_localPlayerProfiles[i], &menu->packet.saved[chosen], PROFILE_BYTES);
            chosenBy[chosen] = 1;
        }
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (chosenBy[i] != 0 || menu->packet.saved[i].player < 0) {
            continue;
        }
        for (j = 0; j < PROFILE_COUNT; j++) {
            if (g_localPlayerProfiles[j].owner < 0) {
                XPlus_CopyBytes(&g_localPlayerProfiles[j], &menu->packet.saved[i], PROFILE_BYTES);
                break;
            }
        }
    }
}
