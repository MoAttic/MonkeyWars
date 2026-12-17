#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_REASSIGNLOCALPROFILES.H"

/* Reorders the four 400-byte player records g_localPlayerProfiles by the players' choices: copies all four to
   the buffer at 0x2E28 of the block g_pakProfileScreenState points to and resets each through Player_InitializeProfile,
   copies back the record each player chose (index at 0xB28 of its 2920-byte record at 0x58) into
   that player's place, and then places every unchosen buffered record whose owner byte 0xD is not
   negative into the first place whose owner byte is still negative, all through XPlus_CopyBytes. */







extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, struct RecordPAKInterfaceReassignLocalProfiles [])
extern void Player_InitializeProfile(struct RecordPAKInterfaceReassignLocalProfiles *);

void PAKInterface_ReassignLocalProfiles(void) {
    s32 used[4];
    s32 size;
    s32 chosen;
    s32 i;
    s32 j;

    size = 400;
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyBytes(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet.saved, g_localPlayerProfiles, 1600);
#else
#line 30
    XPlus_CopyBytes(g_pakProfileScreenState->packet.saved, g_localPlayerProfiles, 1600);
#endif
    for (i = 0; i < 4; i++) {
        Player_InitializeProfile(&g_localPlayerProfiles[i]);
        used[i] = 0;
    }
    for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
        chosen = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].port;
#else
#line 36
        chosen = g_pakProfileScreenState->players[i].port;
#endif
        if (chosen >= 0) {
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyBytes(&g_localPlayerProfiles[i], &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet.saved[chosen], size);
#else
#line 38
            XPlus_CopyBytes(&g_localPlayerProfiles[i], &g_pakProfileScreenState->packet.saved[chosen], size);
#endif
            used[chosen] = 1;
        }
    }
    for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
        if (used[i] != 0 || GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet.saved[i].player < 0) {
#else
#line 43
        if (used[i] != 0 || g_pakProfileScreenState->packet.saved[i].player < 0) {
#endif
            continue;
        }
        for (j = 0; j < 4; j++) {
            if (g_localPlayerProfiles[j].owner < 0) {
#if __SIZEOF_POINTER__ > 4
                XPlus_CopyBytes(&g_localPlayerProfiles[j], &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet.saved[i], size);
#else
#line 48
                XPlus_CopyBytes(&g_localPlayerProfiles[j], &g_pakProfileScreenState->packet.saved[i], size);
#endif
                break;
            }
        }
    }
}
