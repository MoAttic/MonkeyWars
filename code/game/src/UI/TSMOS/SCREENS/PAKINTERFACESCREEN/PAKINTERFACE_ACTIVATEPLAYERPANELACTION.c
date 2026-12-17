#include "COMMON/SCREEN.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "COMMON/MESSAGESEMAPHORE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENURECAT24.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_BEGINSCREENEXIT.H"
#include "FRONTEND/PAKINTERFACE_FINDREADYTRANSFERPLAYER.H"
#include "FRONTEND/PAKINTERFACE_COPYACTIVEPROFILESTOPAKSLOTS.H"
#include "FRONTEND/PAKINTERFACE_BEGINLINKEDPROFILETRANSFER.H"
#include "FRONTEND/PAKINTERFACE_FINDEMPTYPROFILESLOT.H"
#include "FRONTEND/PAKINTERFACE_LOADLINKEDPLAYERPROFILE.H"
#include "FRONTEND/FRONTEND_FINDPROFILEOWNER.H"
#include "FRONTEND/FRONTEND_SETPLAYERPROFILELINK.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"

/* Steps player playerEntryId's menu state machine at 0x58 of its 0xB68-byte record in the block g_pakProfileScreenState points to
   on the event SmpOverlay_GetSlotNodeId reports: each state accepts its events, moves to the next state (by the game
   mode at 0x54 where it matters), updates the player's name records, and refreshes the player through
   PAKInterface_RefreshPlayerPanel_PakinterfaceActivateplayerpanelaction. Returns zero. */
extern u8 g_localPlayerProfiles[];
extern u8 g_playerSettings[];

extern short SmpOverlay_GetSlotNodeId(void *, s32);
extern void SmpOverlay_SetSlotValue(void *, s32, s32);
extern void PAKInterface_RefreshPlayerPanel(s32);
extern s32 PAKInterface_CheckRecordsNoteCapacity(void *, s32 *);
extern s32 PAKInterface_SavePlayerRecords(s32);
extern void Widget_SetWidgetFlag08(void *, s32);

extern s32 Note_DeleteNote(s32, s32);

extern void Player_InitializeProfile(void *);
extern void Note_ProbeStatus(s32);
extern void PAKInterface_ResolvePlayerPakState(s32);
extern void PAKInterface_RelabelSlotRows(s32);


extern s32 Note_RepairId(s32);

s32 PAKInterface_ActivatePlayerPanelAction(s32 unused0, s32 unused1, s32 playerEntryId) {
    s32 answer;
    s32 i;
    s32 j;
    s32 p;
    s32 event;
    s32 slot;
    s32 other;
    s32 q;
    s32 found;
    u8 *node;
    u8 *next;
    u8 *settings;
    u8 c;
    s32 sub;
    s32 mode;

    MarkMenuEventHandled();
    i = 0;
    p = playerEntryId & 0xFFFF;
#if __SIZEOF_POINTER__ > 4
    event = SmpOverlay_GetSlotNodeId(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), p);
#else
#line 65
    event = SmpOverlay_GetSlotNodeId(GUEST_PTR(g_pakProfileScreenState->root, void *), p);
#endif
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state) {
#else
#line 66
    switch (g_pakProfileScreenState->players[p].state) {
#endif
    case 1:
        switch (event) {
#if defined(VERSION_DE)
        case 720:
#elif defined(VERSION_EU_X)
        case 745:
#else
        case 749:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 76
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 77
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 721:
#elif defined(VERSION_EU_X)
        case 746:
#else
        case 750:
#endif
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 87
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
            case 1:
            case 3:
            case 4:
            case 5:
            case 6:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 94
                g_pakProfileScreenState->players[p].state = 14;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 98
                if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                    PAKInterface_BeginLinkedProfileTransfer(p);
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 101
                    g_pakProfileScreenState->players[p].state = 14;
#endif
                }
                PAKInterface_RefreshPlayerPanel(p);
                break;
            case 7:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 26;
#else
#line 106
                g_pakProfileScreenState->players[p].state = 26;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 1;
#else
#line 107
                g_pakProfileScreenState->players[p].next = 1;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            }
            break;
        }
        break;
    case 3:
        switch (event) {
#if defined(VERSION_DE)
        case 728:
#elif defined(VERSION_EU_X)
        case 735:
#else
        case 701:
#endif
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 123
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
            case 1:
            case 3:
            case 4:
            case 5:
            case 6:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 130
                g_pakProfileScreenState->players[p].state = 14;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            case 7:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 26;
#else
#line 134
                g_pakProfileScreenState->players[p].state = 26;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 1;
#else
#line 135
                g_pakProfileScreenState->players[p].next = 1;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 139
                if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                    PAKInterface_BeginLinkedProfileTransfer(p);
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 142
                    g_pakProfileScreenState->players[p].state = 14;
#endif
                }
                PAKInterface_RefreshPlayerPanel(p);
                break;
            }
            break;
#if defined(VERSION_DE)
        case 727:
#elif defined(VERSION_EU_X)
        case 733:
#else
        case 700:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 28;
#else
#line 155
            g_pakProfileScreenState->players[p].state = 28;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 726:
#elif defined(VERSION_EU_X)
        case 734:
#else
        case 702:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 165
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 166
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 15:
        switch (event) {
#if defined(VERSION_DE)
        case 708:
#elif defined(VERSION_EU_X)
        case 748:
#else
        case 752:
#endif
            if (PAKInterface_CheckRecordsNoteCapacity(GUEST_PTR(p, void *), &answer) == 0) {
                if (answer == 1) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 12;
#else
#line 182
                    g_pakProfileScreenState->players[p].state = 12;
#endif
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 11;
#else
#line 184
                    g_pakProfileScreenState->players[p].state = 11;
#endif
                }
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 187
                g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 188
                g_pakProfileScreenState->players[p].state = 2;
#endif
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 709:
#elif defined(VERSION_EU_X)
        case 749:
#else
        case 753:
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 7) {
#else
#line 199
            if (g_pakProfileScreenState->phase == 7) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 26;
#else
#line 200
                g_pakProfileScreenState->players[p].state = 26;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 15;
#else
#line 201
                g_pakProfileScreenState->players[p].next = 15;
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 203
                g_pakProfileScreenState->players[p].state = 14;
#endif
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 16:
        switch (event) {
#if defined(VERSION_DE)
        case 694:
#elif defined(VERSION_EU_X)
        case 708:
#else
        case 696:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].owner = (u8) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record;
#else
#line 218
            g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].owner = (u8) g_pakProfileScreenState->players[p].record;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].player = p;
#else
#line 219
            g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].player = p;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].time = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].profile;
#else
#line 220
            g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].time = g_pakProfileScreenState->players[p].profile;
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 7) {
#else
#line 221
            if (g_pakProfileScreenState->phase == 7) {
#endif
                settings = g_playerSettings;
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].setting[0] = settings[123];
#else
#line 223
                g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].setting[0] = settings[123];
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].setting[1] = settings[125];
#else
#line 224
                g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].setting[1] = settings[125];
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].setting[2] = settings[121];
#else
#line 225
                g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].setting[2] = settings[121];
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].setting[3] = settings[122];
#else
#line 226
                g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].setting[3] = settings[122];
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record].setting[4] = settings[130];
#else
#line 227
                g_pakProfileScreenState->players[p].records[g_pakProfileScreenState->players[p].record].setting[4] = settings[130];
#endif
            }
            if (PAKInterface_SavePlayerRecords(p) == 1) {
#if __SIZEOF_POINTER__ > 4
                switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 230
                switch (g_pakProfileScreenState->phase) {
#endif
                case 0:
                    if (PAKInterface_FindEmptyProfileSlot(p) >= 0) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 23;
#else
#line 233
                        g_pakProfileScreenState->players[p].state = 23;
#endif
                    } else {
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 235
                        g_pakProfileScreenState->players[p].state = 14;
#endif
                    }
                    break;
                case 7:
                    Frontend_SetPlayerProfileLink(p, 0, 0);
                    PAKInterface_LoadLinkedPlayerProfile(0);
                    MarkMenuEventHandled();
                    PAKInterface_BeginScreenExit(9);
                    return 0;
                default:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 245
                    g_pakProfileScreenState->players[p].state = 13;
#endif
                    break;
                }
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
#if defined(VERSION_DE)
        case 693:
#elif defined(VERSION_EU_X)
        case 707:
#else
        case 697:
#endif
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 258
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 23;
#else
#line 260
                g_pakProfileScreenState->players[p].state = 23;
#endif
                break;
            case 1:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 23;
#else
#line 263
                g_pakProfileScreenState->players[p].state = 23;
#endif
                break;
            case 7:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 23;
#else
#line 266
                g_pakProfileScreenState->players[p].state = 23;
#endif
                break;
            default:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 269
                g_pakProfileScreenState->players[p].state = 13;
#endif
                break;
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 12:
        slot = PAKInterface_FindEmptyProfileSlot(p);
        if (slot >= 0) {
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
            node = Node_FindWidgetByResourceId((void*)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].menu, 730);
#else
#line 280
            node = Node_FindWidgetByResourceId((void*)g_pakProfileScreenState->players[p].menu, 730);
#endif
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
            node = Node_FindWidgetByResourceId((void*)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].menu, 690);
#else
#line 282
            node = Node_FindWidgetByResourceId((void*)g_pakProfileScreenState->players[p].menu, 690);
#endif
#else
#if __SIZEOF_POINTER__ > 4
            node = Node_FindWidgetByResourceId(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].menu, void*), 755);
#else
#line 284
            node = Node_FindWidgetByResourceId((void*)g_pakProfileScreenState->players[p].menu, 755);
#endif
#line 285
#endif
            for (j = 0; ((Shared_Item *) node)->flags & 0x10; j++) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[slot].name[j] = *GUEST_GET(GUEST_GET(((Shared_Item *) node)->label, struct WidgetLabelTextView *)->text, u8 *);
#else
#line 287
                g_pakProfileScreenState->players[p].records[slot].name[j] = *(u8 *) ((Shared_Item *) node)->label->text;
#endif
#line 288
#if __SIZEOF_POINTER__ > 4
                next = GUEST_GET(((Shared_Item *) node)->next, u8 *);
#else
#line 288
                next = (u8 *) ((Shared_Item *) node)->next;
#endif
#line 289
                if (next == 0) {
                    break;
                }
                node = next;
            }
            for (j = 6; j > 0; j--) {
#if __SIZEOF_POINTER__ > 4
                c = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[slot].name[j];
#else
#line 295
                c = g_pakProfileScreenState->players[p].records[slot].name[j];
#endif
                if (c != 0 && c != ' ') {
                    break;
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[slot].name[j] = 0;
#else
#line 299
                g_pakProfileScreenState->players[p].records[slot].name[j] = 0;
#endif
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 16;
#else
#line 301
            g_pakProfileScreenState->players[p].state = 16;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record = slot;
#else
#line 302
            g_pakProfileScreenState->players[p].record = slot;
#endif
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 3;
#else
#line 304
            g_pakProfileScreenState->players[p].state = 3;
#endif
        }
        PAKInterface_RefreshPlayerPanel(p);
        break;
    case 11:
        switch (event) {
#if defined(VERSION_DE)
        case 723:
#elif defined(VERSION_EU_X)
        case 728:
#else
        case 722:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 4;
#else
#line 317
            g_pakProfileScreenState->players[p].state = 4;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 724:
#elif defined(VERSION_EU_X)
        case 727:
#else
        case 723:
#endif
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 327
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
            case 1:
            case 3:
            case 4:
            case 5:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 333
                g_pakProfileScreenState->players[p].state = 14;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 337
                if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                    PAKInterface_BeginLinkedProfileTransfer(p);
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 340
                    g_pakProfileScreenState->players[p].state = 14;
#endif
                }
                PAKInterface_RefreshPlayerPanel(p);
                break;
            case 7:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 26;
#else
#line 345
                g_pakProfileScreenState->players[p].state = 26;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 11;
#else
#line 346
                g_pakProfileScreenState->players[p].next = 11;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            }
            break;
        }
        break;
    case 4:
        switch (event) {
#if defined(VERSION_DE)
        case 744:
#elif defined(VERSION_EU_X)
        case 757:
#else
        case 730:
#endif
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 362
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 15;
#else
#line 364
                g_pakProfileScreenState->players[p].state = 15;
#endif
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 367
                g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 368
                g_pakProfileScreenState->players[p].state = 2;
#endif
                break;
            case 7:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 371
                g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 372
                g_pakProfileScreenState->players[p].state = 2;
#endif
                break;
            case 1:
            case 4:
            case 6:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 377
                g_pakProfileScreenState->players[p].state = 14;
#endif
                break;
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 743:
#elif defined(VERSION_EU_X)
        case 758:
#else
        case 729:
#endif
#if __SIZEOF_POINTER__ > 4
            i = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].slot;
#else
#line 389
            i = g_pakProfileScreenState->players[p].slot;
#endif
#if __SIZEOF_POINTER__ > 4
            if (XPlus_ParseDecimalInteger(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].names[i].text) > 0) {
#else
#line 390
            if (XPlus_ParseDecimalInteger(g_pakProfileScreenState->players[p].names[i].text) > 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 8;
#else
#line 391
                g_pakProfileScreenState->players[p].state = 8;
#endif
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
        }
        break;
    case 8:
        switch (event) {
#if defined(VERSION_DE)
        case 756:
#elif defined(VERSION_EU_X)
        case 738:
#else
        case 720:
#endif
#if __SIZEOF_POINTER__ > 4
            if (Note_DeleteNote(p, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].slot) == 0) {
#else
#line 406
            if (Note_DeleteNote(p, g_pakProfileScreenState->players[p].slot) == 0) {
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
                if (XPlus_CompareStringsIgnoreCase((u8 *)GUEST_GET(g_pakProfileGameNames[g_languageIndex], char *),
#else
#line 408
                if (XPlus_CompareStringsIgnoreCase((u8 *)g_pakProfileGameNames[g_languageIndex],
#endif
#else
#if __SIZEOF_POINTER__ > 4
                if (XPlus_CompareStringsIgnoreCase((u8 *)GUEST_GET(g_pakProfileGameNameFixed, char *),
#else
#line 410
                if (XPlus_CompareStringsIgnoreCase((u8 *)g_pakProfileGameNameFixed,
#endif
#endif
#if __SIZEOF_POINTER__ > 4
                                     GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].names[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].slot].code) == 0) {
#else
#line 412
                                     g_pakProfileScreenState->players[p].names[g_pakProfileScreenState->players[p].slot].code) == 0) {
#endif
                    for (j = 0; j < 4; j++) {
#if __SIZEOF_POINTER__ > 4
                        found = Frontend_FindProfileOwner(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].profile, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[j].owner);
#else
#line 414
                        found = Frontend_FindProfileOwner(g_pakProfileScreenState->players[p].profile, g_pakProfileScreenState->players[p].records[j].owner);
#endif
                        if (found != -1) {
                            Player_InitializeProfile(&((Profile *) g_localPlayerProfiles)[found]);
                        }
                    }
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 4;
#else
#line 420
                g_pakProfileScreenState->players[p].state = 4;
#endif
                PAKInterface_RefreshPlayerPanel(p);
            } else {
                Note_ProbeStatus(p);
                PAKInterface_ResolvePlayerPakState(p);
            }
            break;
#if defined(VERSION_DE)
        case 757:
#elif defined(VERSION_EU_X)
        case 737:
#else
        case 719:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 4;
#else
#line 434
            g_pakProfileScreenState->players[p].state = 4;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 7:
        switch (event) {
#if defined(VERSION_DE)
        case 752:
#elif defined(VERSION_EU_X)
        case 742:
#else
        case 717:
#endif
#if __SIZEOF_POINTER__ > 4
            i = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice;
#else
#line 448
            i = g_pakProfileScreenState->players[p].choice;
#endif
#if __SIZEOF_POINTER__ > 4
            other = Frontend_FindProfileOwner(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].profile, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[i].owner);
#else
#line 449
            other = Frontend_FindProfileOwner(g_pakProfileScreenState->players[p].profile, g_pakProfileScreenState->players[p].records[i].owner);
#endif
            if (other != -1) {
                Player_InitializeProfile(&((Profile *) g_localPlayerProfiles)[other]);
            }
#if __SIZEOF_POINTER__ > 4
            Player_InitializeProfile(&GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[i]);
#else
#line 453
            Player_InitializeProfile(&g_pakProfileScreenState->players[p].records[i]);
#endif
            if (PAKInterface_SavePlayerRecords(p) == 1) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub == 5) {
#else
#line 455
                if (g_pakProfileScreenState->players[p].sub == 5) {
#endif
#if __SIZEOF_POINTER__ > 4
                    switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 456
                    switch (g_pakProfileScreenState->phase) {
#endif
                    case 0:
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 458
                        g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 459
                        g_pakProfileScreenState->players[p].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 12;
#else
#line 460
                        g_pakProfileScreenState->players[p].next = 12;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub = 0;
#else
#line 461
                        g_pakProfileScreenState->players[p].sub = 0;
#endif
                        break;
                    case 2:
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 9;
#else
#line 464
                        g_pakProfileScreenState->players[p].next = 9;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 465
                        g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 466
                        g_pakProfileScreenState->players[p].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub = 3;
#else
#line 467
                        g_pakProfileScreenState->players[p].sub = 3;
#endif
                        break;
                    default:
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 470
                        g_pakProfileScreenState->players[p].state = 13;
#endif
                        break;
                    }
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 474
                    g_pakProfileScreenState->players[p].state = 13;
#endif
                }
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
#if defined(VERSION_DE)
        case 753:
#elif defined(VERSION_EU_X)
        case 741:
#else
        case 716:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 486
            g_pakProfileScreenState->players[p].state = 13;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 9:
        switch (event) {
#if defined(VERSION_DE)
        case 689:
#elif defined(VERSION_EU_X)
        case 683:
#else
        case 713:
#endif
            slot = PAKInterface_FindEmptyProfileSlot(p);
            if (slot >= 0) {
#if __SIZEOF_POINTER__ > 4
                XPlus_CopyBytes(&GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[slot],
                                 &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[0].player].records[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[0].entry],
                                 400);
#else
#line 502
                XPlus_CopyBytes(&g_pakProfileScreenState->players[p].records[slot],
                                 &g_pakProfileScreenState->players[g_pakProfileScreenState->links[0].player].records[g_pakProfileScreenState->links[0].entry],
                                 400);
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].record = slot;
#else
#line 505
                g_pakProfileScreenState->players[p].record = slot;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[slot].owner = slot;
#else
#line 506
                g_pakProfileScreenState->players[p].records[slot].owner = slot;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].records[slot].time = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].profile;
#else
#line 507
                g_pakProfileScreenState->players[p].records[slot].time = g_pakProfileScreenState->players[p].profile;
#endif
            }
            if (PAKInterface_SavePlayerRecords(p) == 1) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 2) {
#else
#line 510
                if (g_pakProfileScreenState->phase == 2) {
#endif
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 511
                    if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                        PAKInterface_BeginLinkedProfileTransfer(p);
                    } else {
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 514
                        g_pakProfileScreenState->players[p].state = 14;
#endif
                    }
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 517
                    g_pakProfileScreenState->players[p].state = 13;
#endif
                }
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
#if defined(VERSION_DE)
        case 690:
#elif defined(VERSION_EU_X)
        case 684:
#else
        case 712:
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 2) {
#else
#line 529
            if (g_pakProfileScreenState->phase == 2) {
#endif
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 530
                if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                    PAKInterface_BeginLinkedProfileTransfer(p);
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 533
                    g_pakProfileScreenState->players[p].state = 14;
#endif
                }
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 536
                g_pakProfileScreenState->players[p].state = 13;
#endif
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 13:
#if defined(VERSION_DE)
        if (event == 717) {
#elif defined(VERSION_EU_X)
        if (event == 765) {
#else
        if (event == 693) {
#endif
#if __SIZEOF_POINTER__ > 4
            sub = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub;
#else
#line 550
            sub = g_pakProfileScreenState->players[p].sub;
#endif
            switch (sub) {
            case 3:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 17;
#else
#line 553
                g_pakProfileScreenState->players[p].state = 17;
#endif
#if __SIZEOF_POINTER__ > 4
                q = ((int (*)(u8 *)) PAKInterface_FindReadyTransferPlayer)((u8 *) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + p * sizeof(PakProfilePanelState));
#else
#line 554
                q = ((int (*)(u8 *)) PAKInterface_FindReadyTransferPlayer)((u8 *) g_pakProfileScreenState + p * sizeof(PakProfilePanelState));
#endif
                if (q >= 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].back = 2;
#else
#line 556
                    g_pakProfileScreenState->players[q].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].state = 2;
#else
#line 557
                    g_pakProfileScreenState->players[q].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].next = 13;
#else
#line 558
                    g_pakProfileScreenState->players[q].next = 13;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].sub = 3;
#else
#line 559
                    g_pakProfileScreenState->players[q].sub = 3;
#endif
                    PAKInterface_RefreshPlayerPanel(q);
                }
                break;
            case 6:
#if __SIZEOF_POINTER__ > 4
                switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 564
                switch (g_pakProfileScreenState->phase) {
#endif
                case 1:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 17;
#else
#line 566
                    g_pakProfileScreenState->players[p].state = 17;
#endif
#if __SIZEOF_POINTER__ > 4
                    q = ((int (*)(u8 *)) PAKInterface_FindReadyTransferPlayer)((u8 *) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + p * sizeof(PakProfilePanelState));
#else
#line 567
                    q = ((int (*)(u8 *)) PAKInterface_FindReadyTransferPlayer)((u8 *) g_pakProfileScreenState + p * sizeof(PakProfilePanelState));
#endif
                    if (q >= 0) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].back = 2;
#else
#line 569
                        g_pakProfileScreenState->players[q].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].state = 2;
#else
#line 570
                        g_pakProfileScreenState->players[q].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].next = 13;
#else
#line 571
                        g_pakProfileScreenState->players[q].next = 13;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[q].sub = sub;
#else
#line 572
                        g_pakProfileScreenState->players[q].sub = sub;
#endif
                        PAKInterface_RefreshPlayerPanel(q);
                    }
                    break;
                case 7:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 26;
#else
#line 577
                    g_pakProfileScreenState->players[p].state = 26;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 13;
#else
#line 578
                    g_pakProfileScreenState->players[p].next = 13;
#endif
                    break;
                }
                break;
            case 0:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 583
                g_pakProfileScreenState->players[p].state = 14;
#endif
                break;
            case 5:
#if __SIZEOF_POINTER__ > 4
                mode = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase;
#else
#line 586
                mode = g_pakProfileScreenState->phase;
#endif
                switch (mode) {
                case 3:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 589
                    g_pakProfileScreenState->players[p].state = 14;
#endif
                    break;
                case 0:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 592
                    g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 593
                    g_pakProfileScreenState->players[p].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 12;
#else
#line 594
                    g_pakProfileScreenState->players[p].next = 12;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub = 0;
#else
#line 595
                    g_pakProfileScreenState->players[p].sub = 0;
#endif
                    break;
                case 2:
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = mode;
#else
#line 598
                    g_pakProfileScreenState->players[p].back = mode;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = mode;
#else
#line 599
                    g_pakProfileScreenState->players[p].state = mode;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 9;
#else
#line 600
                    g_pakProfileScreenState->players[p].next = 9;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub = 3;
#else
#line 601
                    g_pakProfileScreenState->players[p].sub = 3;
#endif
                    break;
                }
                break;
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        i = 0;
        switch (event) {
#if defined(VERSION_DE)
        case 715:
#elif defined(VERSION_EU_X)
        case 760:
#else
        case 691:
#endif
            i = 1;
            break;
#if defined(VERSION_DE)
        case 716:
#elif defined(VERSION_EU_X)
        case 764:
#else
        case 688:
#endif
            i = 2;
            break;
#if defined(VERSION_DE)
        case 712:
#elif defined(VERSION_EU_X)
        case 763:
#else
        case 692:
#endif
            i = 3;
            break;
        }
#if __SIZEOF_POINTER__ > 4
        switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub) {
#else
#line 639
        switch (g_pakProfileScreenState->players[p].sub) {
#endif
        case 0:
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].used[i] == 1) {
#else
#line 643
            if (g_pakProfileScreenState->players[p].used[i] == 1) {
#endif
                Frontend_SetPlayerProfileLink(p, i, 0);
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice = i;
#else
#line 645
                g_pakProfileScreenState->players[p].choice = i;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 27;
#else
#line 646
                g_pakProfileScreenState->players[p].state = 27;
#endif
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
        case 6:
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 651
            switch (g_pakProfileScreenState->phase) {
#endif
            case 1:
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].used[i] == 1) {
#else
#line 653
                if (g_pakProfileScreenState->players[p].used[i] == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice = i;
#else
#line 654
                    g_pakProfileScreenState->players[p].choice = i;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 22;
#else
#line 655
                    g_pakProfileScreenState->players[p].state = 22;
#endif
                    PAKInterface_RefreshPlayerPanel(p);
                }
                break;
            case 7:
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].used[i] == 1) {
#else
#line 660
                if (g_pakProfileScreenState->players[p].used[i] == 1) {
#endif
                    Frontend_SetPlayerProfileLink(p, i, 0);
                    PAKInterface_LoadLinkedPlayerProfile(0);
                    MarkMenuEventHandled();
                    PAKInterface_BeginScreenExit(9);
                    return 0;
                }
                break;
            }
            break;
        case 5:
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 671
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
            case 2:
            case 3:
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].used[i] != 2) {
#else
#line 675
                if (g_pakProfileScreenState->players[p].used[i] != 2) {
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice = i;
#else
#line 676
                    g_pakProfileScreenState->players[p].choice = i;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 7;
#else
#line 677
                    g_pakProfileScreenState->players[p].state = 7;
#endif
                    PAKInterface_RefreshPlayerPanel(p);
                }
                break;
            }
            break;
        }
        break;
    case 22:
        switch (event) {
#if defined(VERSION_DE)
        case 652:
#elif defined(VERSION_EU_X)
        case 660:
#else
        case 651:
#endif
            i = 0;
            break;
#if defined(VERSION_DE)
        case 654:
#elif defined(VERSION_EU_X)
        case 662:
#else
        case 653:
#endif
            i = 1;
            break;
#if defined(VERSION_DE)
        case 656:
#elif defined(VERSION_EU_X)
        case 664:
#else
        case 655:
#endif
            i = 2;
            break;
#if defined(VERSION_DE)
        case 658:
#elif defined(VERSION_EU_X)
        case 666:
#else
        case 657:
#endif
            i = 3;
            break;
#if defined(VERSION_DE)
        case 651:
#elif defined(VERSION_EU_X)
        case 659:
#else
        case 650:
#endif
            PAKInterface_BeginScreenExit(3);
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        Frontend_SetPlayerProfileLink(p, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice, i);
#else
#line 733
        Frontend_SetPlayerProfileLink(p, g_pakProfileScreenState->players[p].choice, i);
#endif
        PAKInterface_LoadLinkedPlayerProfile(i);
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((void*)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].notes[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice], 713), 1);
#else
#line 736
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((void*)g_pakProfileScreenState->players[p].notes[g_pakProfileScreenState->players[p].choice], 713), 1);
#endif
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((void*)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].notes[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice], 761), 1);
#else
#line 738
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((void*)g_pakProfileScreenState->players[p].notes[g_pakProfileScreenState->players[p].choice], 761), 1);
#endif
#else
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].notes[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice], void*), 689), 1);
#else
#line 740
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((void*)g_pakProfileScreenState->players[p].notes[g_pakProfileScreenState->players[p].choice], 689), 1);
#endif
#line 741
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].used[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].choice] = 0;
#else
#line 742
        g_pakProfileScreenState->players[p].used[g_pakProfileScreenState->players[p].choice] = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[i].state = 0;
#else
#line 743
        g_pakProfileScreenState->links[i].state = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].port = i;
#else
#line 744
        g_pakProfileScreenState->players[p].port = i;
#endif
        PAKInterface_RelabelSlotRows(p);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 746
        g_pakProfileScreenState->players[p].state = 13;
#endif
        PAKInterface_RefreshPlayerPanel(p);
        break;
    case 27:
        switch (event) {
#if defined(VERSION_DE)
        case 661:
#elif defined(VERSION_EU_X)
        case 670:
#else
        case 664:
#endif
            PAKInterface_BeginScreenExit(3);
            return 0;
#if defined(VERSION_DE)
        case 662:
#elif defined(VERSION_EU_X)
        case 671:
#else
        case 665:
#endif
            i = 0;
            break;
#if defined(VERSION_DE)
        case 664:
#elif defined(VERSION_EU_X)
        case 673:
#else
        case 667:
#endif
            i = 1;
            break;
#if defined(VERSION_DE)
        case 666:
#elif defined(VERSION_EU_X)
        case 675:
#else
        case 669:
#endif
            i = 2;
            break;
#if defined(VERSION_DE)
        case 668:
#elif defined(VERSION_EU_X)
        case 677:
#else
        case 671:
#endif
            i = 3;
            break;
        }
        if (i != p) {
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_SetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), p, 1);
#else
#line 798
            SmpOverlay_SetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), p, 1);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].back = 2;
#else
#line 799
            g_pakProfileScreenState->players[i].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].state = 2;
#else
#line 800
            g_pakProfileScreenState->players[i].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].next = 9;
#else
#line 801
            g_pakProfileScreenState->players[i].next = 9;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].sub = 3;
#else
#line 802
            g_pakProfileScreenState->players[i].sub = 3;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[i].host = 1;
#else
#line 803
            g_pakProfileScreenState->players[i].host = 1;
#endif
            PAKInterface_RefreshPlayerPanel(i);
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 9;
#else
#line 806
            g_pakProfileScreenState->players[p].state = 9;
#endif
            PAKInterface_RefreshPlayerPanel(p);
        }
        break;
    case 6:
        switch (event) {
#if defined(VERSION_DE)
        case 686:
#elif defined(VERSION_EU_X)
        case 714:
#else
        case 745:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 819
            g_pakProfileScreenState->players[p].state = 14;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 687:
#elif defined(VERSION_EU_X)
        case 713:
#else
        case 744:
#endif
            PAKInterface_CopyActiveProfilesToPakSlots(p);
            if (PAKInterface_SavePlayerRecords(p) == 1) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 831
                g_pakProfileScreenState->players[p].state = 14;
#endif
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
        }
        break;
    case 21:
        switch (event) {
#if defined(VERSION_DE)
        case 680:
#elif defined(VERSION_EU_X)
        case 731:
#else
        case 738:
#endif
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase) {
#else
#line 846
            switch (g_pakProfileScreenState->phase) {
#endif
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 853
                g_pakProfileScreenState->players[p].state = 14;
#endif
                PAKInterface_RefreshPlayerPanel(p);
                break;
            }
            break;
#if defined(VERSION_DE)
        case 679:
#elif defined(VERSION_EU_X)
        case 730:
#else
        case 739:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 865
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 866
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 23:
        switch (event) {
#if defined(VERSION_DE)
        case 696:
#elif defined(VERSION_EU_X)
        case 703:
#else
        case 685:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 12;
#else
#line 880
            g_pakProfileScreenState->players[p].state = 12;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 697:
#elif defined(VERSION_EU_X)
        case 704:
#else
        case 686:
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 7) {
#else
#line 890
            if (g_pakProfileScreenState->phase == 7) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 26;
#else
#line 891
                g_pakProfileScreenState->players[p].state = 26;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].next = 23;
#else
#line 892
                g_pakProfileScreenState->players[p].next = 23;
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 894
                g_pakProfileScreenState->players[p].state = 14;
#endif
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 24:
        switch (event) {
#if defined(VERSION_DE)
        case 702:
#elif defined(VERSION_EU_X)
        case 688:
#else
        case 683:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 13;
#else
#line 909
            g_pakProfileScreenState->players[p].state = 13;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].sub = 5;
#else
#line 910
            g_pakProfileScreenState->players[p].sub = 5;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 701:
#elif defined(VERSION_EU_X)
        case 687:
#else
        case 682:
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 920
            if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                PAKInterface_BeginLinkedProfileTransfer(p);
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 923
                g_pakProfileScreenState->players[p].state = 14;
#endif
            }
            PAKInterface_RefreshPlayerPanel(p);
            break;
        }
        break;
    case 25:
#if defined(VERSION_DE)
        if (event == 699) {
#elif defined(VERSION_EU_X)
        if (event == 701) {
#else
        if (event == 747) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].host == 1) {
#else
#line 937
            if (g_pakProfileScreenState->players[p].host == 1) {
#endif
                PAKInterface_BeginLinkedProfileTransfer(p);
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 14;
#else
#line 940
                g_pakProfileScreenState->players[p].state = 14;
#endif
            }
            PAKInterface_RefreshPlayerPanel(p);
        }
        break;
    case 26:
        switch (event) {
#if defined(VERSION_DE)
        case 704:
#elif defined(VERSION_EU_X)
        case 698:
#else
        case 679:
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[0].back = 2;
#else
#line 954
            g_pakProfileScreenState->players[0].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[0].state = 2;
#else
#line 955
            g_pakProfileScreenState->players[0].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[0].next = 13;
#else
#line 956
            g_pakProfileScreenState->players[0].next = 13;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[0].sub = 6;
#else
#line 957
            g_pakProfileScreenState->players[0].sub = 6;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#if defined(VERSION_DE)
        case 705:
#elif defined(VERSION_EU_X)
        case 699:
#else
        case 680:
#endif
            Player_InitializeProfileSlot(0);
            MarkMenuEventHandled();
            PAKInterface_BeginScreenExit(9);
            return 0;
        }
        break;
#if defined(VERSION_EU_X)

#else
#endif
    case 28:
        switch (event) {
#if defined(VERSION_DE)
        case 674:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 981
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 982
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
        case 675:
#elif defined(VERSION_EU_X)
        case 718:
#else
        case 735:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 990
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 991
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
        case 736:
#endif
            if (Note_RepairId(p) != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 29;
#else
#line 997
                g_pakProfileScreenState->players[p].state = 29;
#endif
                PAKInterface_RefreshPlayerPanel(p);
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 1000
                g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 1001
                g_pakProfileScreenState->players[p].state = 2;
#endif
                PAKInterface_RefreshPlayerPanel(p);
            }
            break;
#if defined(VERSION_EU_X)
        case 719:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 1007
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 1008
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
            break;
#else
#endif
        }
        break;
#if defined(VERSION_EU_X)
#else

#endif
    case 29:
#if defined(VERSION_DE)
        if (event == 677) {
#elif defined(VERSION_EU_X)
        if (event == 716) {
#else
        if (event == 704) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].back = 2;
#else
#line 1027
            g_pakProfileScreenState->players[p].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[p].state = 2;
#else
#line 1028
            g_pakProfileScreenState->players[p].state = 2;
#endif
            PAKInterface_RefreshPlayerPanel(p);
        }
        break;
    }
    return 0;
}
