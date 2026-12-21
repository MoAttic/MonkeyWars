#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PAK_MENU.H"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/LONE/g_pakProfileActionDialogResource.H"
#include "COMMON/LONE/g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RECORDRECAT1C.H"
#include "COMMON/MENURECAT24.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

/* Enters pak menu mode 1. It sets the mode flags and clears flag 0x01000000 of menu item 20. When a message is pending
   (g_pakPlayerMessagePending) the player's message list is shown through Menu_OpenDialog. Otherwise the Controller Pak
   on the selected channel is probed. Snapshot_MarkSaveNotes runs when Note_GetStatus reports none, and a ready, an id
   repair or a not ready prompt is shown according to Note_IsChannelReady and Note_NeedsIdRepair. */

enum { FLAGGED_MENU_ITEM = 20, NOTE_COUNT = 16, SAVE_SCORE = 123, SNAPSHOT_NOTE_EXTRA_BYTES = 1552 };
#define PAK_MENU_ITEM_FLAG 0x01000000u

extern s32 g_pakUseScannedChannel;
extern s32 g_pakPlayerMessagePending;
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])

extern void Note_ProbeStatus(s32 ch);
extern s32 Note_GetStatus(s32 ch);
extern s32 Note_IsChannelReady(s32 ch);
extern s32 Note_NeedsIdRepair(s32 ch);
extern void Menu_OpenDialog(char *, char *, int, int, int);

void Snapshot_BeginProfileLoad(Shared_PakMenu *menu) {
    PakNotesMenuItem *items = GUEST_GET(menu->items, PakNotesMenuItem *);
    s32 ch;
    const int player = (int)GUEST_GET_WORD(menu->player);
    const int slot = (int)GUEST_GET_WORD(menu->slot);

    ch = (s32)GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
    g_pakSaveMenuActiveDe = 0;
    g_pakNoteSelectProbesNote = 0;
    g_pakProfileLoadActive = 1;
    g_pakProfileLoadMode_de = 1;
    g_pakNoteTitleSelector = 1;
    g_pakMenuPromptAccepted = 0;
    g_pakUseScannedChannel = 0;
    items[FLAGGED_MENU_ITEM].flags &= ~PAK_MENU_ITEM_FLAG;
    if (g_pakPlayerMessagePending != 0) {
        g_pakMenuPromptAccepted = 1;
        Menu_OpenDialog(
            (char *)&((GameplayCamera *)GUEST_GET(((ActorOwnerView *)GUEST_GET(menu->player, ActorOwnerView *))->owner,
                                                  GameplayCamera *))
                         ->messageList,
            g_pakStatusPromptAlternate, player, slot, 0);
        return;
    }
    Note_ProbeStatus(ch);
    if (Note_GetStatus(ch) == 0) {
        Snapshot_MarkSaveNotes(menu);
        return;
    }
    g_pakMenuPromptAccepted = 1;
    if (Note_IsChannelReady(ch) != 0) {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelReadyMessage_SnapshotCheckstatusprompt, player, slot,
                        GUEST_WORD(int, g_pakStatusPromptAlternate));
    } else if (Note_NeedsIdRepair(ch) != 0) {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, player,
                        slot, GUEST_WORD(int, g_pakProfileActionDialogResource));
    } else {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, player, slot,
                        GUEST_WORD(int, g_pakStatusPromptAlternate));
    }
}

extern s32 g_worldSnapshotNoteBytes;

extern s32 Note_GetNoteGameName(s32 ch, s32 index, u8 **state);
extern void Note_DecodeNoteText(u8 *state, u8 *name, s32 size);
extern s32 Note_GetFreePages(s32 ch, s32 *freeSpace);
extern s32 Note_CountFreeNotes(s32 ch, s32 *noteCount);
extern u32 Note_BytesToPakPages(u32 size);

/* Whether one of the 16 notes of the pak on channel ch is named wanted. */
static s32 pak_has_note_named(s32 ch, char *wanted) {
    u8 name[NOTE_COUNT];
    u8 *state;
    s32 i;

    for (i = 0; i < NOTE_COUNT; i++) {
        Note_GetNoteGameName(ch, i, &state);
        Note_DecodeNoteText(state, name, NOTE_COUNT);
        if (XPlus_CompareStrings(name, wanted) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Rates the Controller Pak on channel ch as a save target. When one of its 16 notes is named g_pakProfileGameNameFixed or
   g_pakSnapshotGameNameFixed it selects the pak with score 123 and returns 1. Otherwise it reads the pak's free pages
   and note count. A readable pak with no free note or too few free pages is recorded as the best candidate when its need
   beats the current score, and 0 is returned. A readable pak with room returns 1, and a read error returns 0. */
s32 Snapshot_EvaluateSaveChannel(void *unused, s32 ch, s32 *bestCh, s32 *bestScore) {
    s32 freeSpace;
    s32 noteCount;
    s32 result;
    s32 need;
    const s32 foundProfile = pak_has_note_named(ch, GUEST_GET(g_pakProfileGameNameFixed, char *));
    const s32 foundSnapshot = pak_has_note_named(ch, GUEST_GET(g_pakSnapshotGameNameFixed, char *));

    (void)unused;
    if (foundProfile || foundSnapshot) {
        *bestCh = ch;
        *bestScore = SAVE_SCORE;
        return 1;
    }
    result = Note_GetFreePages(g_introSelectedItem, &freeSpace);
    if (result == 0) {
        result = Note_CountFreeNotes(g_introSelectedItem, &noteCount);
        if (result == 0) {
            need = (s32)Note_BytesToPakPages((u32)(g_worldSnapshotNoteBytes + SNAPSHOT_NOTE_EXTRA_BYTES));
            if (noteCount == 0 || freeSpace < need) {
                if (*bestScore < need) {
                    *bestScore = need;
                    *bestCh = ch;
                }
                return 0;
            }
        }
    }
    return result == 0;
}
