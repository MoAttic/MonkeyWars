#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/LONE/g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RECORDRECAT1C.H"
#include "COMMON/MENURECAT24.H"
#include "TYPES.H"
#include "input/in_pakfmt.h"

/* Enters pak menu mode 2. It sets the mode flags and shows the not ready prompt when a message is pending
   (g_pakPlayerMessagePending). Otherwise it clears flag 0x01000000 of menu item 20, probes the Controller Pak on the
   selected channel, falls back to Snapshot_MarkSaveNotes when Note_GetStatus reports none, and shows the ready, id
   repair or not ready prompt according to Note_IsChannelReady and Note_NeedsIdRepair. */

enum { FLAGGED_MENU_ITEM = 20 };
#define PAK_MENU_ITEM_FLAG 0x01000000u

extern s32 g_pakUseScannedChannel;
extern s32 g_pakPlayerMessagePending;
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])
extern char g_controllerPakNotReadyDialogResource[];
extern unsigned char g_controllerPakReadyDialogResource[];
extern char g_pakChannelReadyMessage_SnapshotCheckstatusprompt[];
extern char g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt[];

extern void Note_ProbeStatus(s32 ch);
extern s32 Note_GetStatus(s32 ch);
extern s32 Note_IsChannelReady(s32 ch);
extern s32 Note_NeedsIdRepair(s32 ch);
extern void Menu_OpenDialog(char *, char *, int, int, int);

void Snapshot_BeginBlockLoad(Shared_PakMenu *menu)
{
  const int player = (int)GUEST_GET_WORD(menu->player);
  const int slot = (int)GUEST_GET_WORD(menu->slot);
  s32 ch;

  g_pakNoteTitleSelector = 2;
  g_pakSaveMenuActiveDe = 0;
  g_pakNoteSelectProbesNote = 0;
  g_pakProfileLoadActive = 1;
  g_pakProfileLoadMode_de = 0;
  g_pakMenuPromptAccepted = 0;
  g_pakUseScannedChannel = 0;
  ch = (s32)GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
  if (g_pakPlayerMessagePending != 0)
  {
    g_pakMenuPromptAccepted = 1;
    Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakNotReadyDialogResource, player, slot, 0);
    return;
  }
  GUEST_GET(menu->items, struct PakNotesMenuItem *)[FLAGGED_MENU_ITEM].flags &= ~PAK_MENU_ITEM_FLAG;
  Note_ProbeStatus((s32)GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort);
  if (Note_GetStatus(ch) == 0)
  {
    Snapshot_MarkSaveNotes(menu);
    return;
  }
  g_pakMenuPromptAccepted = 1;
  if (Note_IsChannelReady(ch) != 0)
  {
    Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelReadyMessage_SnapshotCheckstatusprompt, player, slot, 1);
  }
  else if (Note_NeedsIdRepair(ch) != 0)
  {
    Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, player, slot,
                    GUEST_WORD(int, g_controllerPakReadyDialogResource));
  }
  else
  {
    Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, player, slot,
                    GUEST_WORD(int, g_controllerPakNotReadyDialogResource));
  }
}

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAK_SAVE_TEXT.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
extern void Cache_ReleaseResource(void *, void *);
extern GUEST_PTR_FIELD(void *) g_pakSnapshotResourceHandle;
extern GUEST_PTR_FIELD(void *) g_pakLoadedNoteResourceHandle;
extern GUEST_FIELD(void *) g_controllerPakSnapshotPayload;
extern struct Saved g_pakControllerRecord;
#define g_pakControllerRecord STORAGE_VIEW(g_pakControllerRecord, char [])
extern char g_pakPortZeroPrompt_de[];
extern char g_pakPortOnePrompt_de[];
extern char g_pakPortTwoPrompt_de[];
extern char g_pakPortThreePrompt_de[];
extern u32 Note_BytesToPakPages(u32);
extern s32 Note_GetFreePages(s32, s32 *);
extern s32 Note_CountFreeNotes(s32, s32 *);
extern s32 Note_FindFreeNoteExtension(s32, char *);
extern s32 Note_SaveNote(s32, s32, void *, char *, char *, char *);
extern void Cache_DrainAndCompactResources(s32);

enum { CONTROLLER_RECORD_BYTES = 24 };

/* The channel to save to, and the player that asked (none for a scanned channel). */
static ActorOwnerView *record_channel(Shared_PakMenu *menu, s32 *channel) {
    if (g_pakUseScannedChannel != 0) {
        *channel = g_introSelectedItem;
        return 0;
    }
    *channel = (s32)GUEST_GET(menu->owner, PakMenuSlot *)->controllerPort;
    return GUEST_GET(menu->player, ActorOwnerView *);
}

static char *record_channel_label(s32 channel) {
    switch (channel) {
    case 1:
        return g_pakPortOnePrompt_de;
    case 2:
        return g_pakPortTwoPrompt_de;
    case 3:
        return g_pakPortThreePrompt_de;
    default:
        return g_pakPortZeroPrompt_de;
    }
}

/* Releases the pending snapshot and note buffers and clears the handles. */
static void release_pending_buffers(void) {
    void *snapshotHandle = GUEST_GET(g_pakSnapshotResourceHandle, void *);
    void *noteHandle = GUEST_GET(g_pakLoadedNoteResourceHandle, void *);

    if (snapshotHandle != 0 || noteHandle != 0) {
        Cache_DrainAndCompactResources(0);
    }
    if (snapshotHandle != 0) {
        Cache_ReleaseResource(0, snapshotHandle);
    }
    if (noteHandle != 0) {
        Cache_ReleaseResource(0, noteHandle);
    }
    GUEST_SET(g_pakSnapshotResourceHandle, 0);
    GUEST_SET(g_pakLoadedNoteResourceHandle, 0);
    GUEST_SET(g_pakSaveSnapshot, 0);
    g_controllerPakSnapshotPayload = 0;
}

/* Shows text for the player, whose controller word is the title and last argument. */
static void open_save_dialog(char *text, ActorOwnerView *player, int last) {
    Menu_OpenDialog(g_matchEndingTeamWheelClose, text, GUEST_WORD(int, player),
                    (int)GUEST_GET_WORD(player->controller), last);
}

/* Saves the small Controller Pak record when capacity allows, releases the pending resources, and shows the
   channel specific success or error dialog. Returns 0 when there is no room, else 1. */
s32 Snapshot_SaveControllerRecord(s32 unused, struct Shared_PakMenu *menu, s32 unusedEvent)
{
    ActorOwnerView *player;
    char extension[8];
    s32 channel, freeBytes, slots, required, status = 0;
    s32 insufficient = 1;
    s32 attempted = 0;

    (void)unused;
    (void)unusedEvent;
    player = record_channel(menu, &channel);
    if (g_pakSaveMenuActiveDe != 0) {
        required = (s32)Note_BytesToPakPages(CONTROLLER_RECORD_BYTES);
        status = Note_GetFreePages(channel, &freeBytes);
        if (status == 0) {
            if (required <= freeBytes) {
                status = Note_CountFreeNotes(channel, &slots);
                if (status == 0 && slots != 0) {
                    insufficient = 0;
                    status = Note_FindFreeNoteExtension(channel, extension);
                    if (status == 0) {
                        attempted = 1;
                        /* The note holds the cartridge's bytes: card order settings, then the CRC-32 (in_pakfmt.h). */
                        in_pakfmt_control_encode((unsigned char *)g_pakControllerRecord);
                        status = Note_SaveNote(channel, CONTROLLER_RECORD_BYTES, g_pakControllerRecord,
                                               RW_PAK_RECORD_TITLE, extension, RW_PAK_GAME_CODE);
                        in_pakfmt_control_decode((unsigned char *)g_pakControllerRecord);
                    }
                }
            }
            if (insufficient != 0) {
                open_save_dialog(rw_pak_no_space_dialog(), player, (int)GUEST_GET_WORD(menu->dialogData));
                return 0;
            }
        }
    }
    release_pending_buffers();
    if (!attempted) return 1;
    open_save_dialog(status == 0 ? rw_pak_save_success_dialog() : rw_pak_save_error_dialog(), player,
                     GUEST_WORD(int, record_channel_label(channel)));
    return 1;
}

extern u32 g_worldSnapshotNoteBytes;
extern char g_pakSnapshotCapacityPromptEuX[];

/* Saves the snapshot only when both page and note capacity are available. The pending resources are kept while the
   not enough room prompt shows, and the prompt returns 0. */
s32 Snapshot_SaveSnapshotAndClose(void *unused, Shared_PakMenu *menu) {
    ActorOwnerView *player;
    char extension[8];
    s32 channel, freePages, freeNotes;
    s32 snapshotBytes, required, status;
    s32 showPrompt = 1;

    (void)unused;
    player = record_channel(menu, &channel);
    snapshotBytes = (s32)(g_worldSnapshotNoteBytes + sizeof(SaveSnapshot));
    if (g_pakSaveMenuActiveDe != 0) {
        required = (s32)Note_BytesToPakPages((u32)snapshotBytes);
        status = Note_GetFreePages(channel, &freePages);
        if (status == 0) {
            if (required <= freePages) {
                if (Note_CountFreeNotes(channel, &freeNotes) == 0 && freeNotes != 0) {
                    showPrompt = 0;
                    if (Note_FindFreeNoteExtension(channel, extension) == 0) {
                        Note_SaveNote(channel, snapshotBytes, GUEST_GET(g_pakSaveSnapshot, SaveSnapshot *),
                                      RW_PAK_SNAPSHOT_TITLE, extension, RW_PAK_GAME_CODE);
                    }
                }
            }
            if (showPrompt != 0) {
                open_save_dialog(g_pakSnapshotCapacityPromptEuX, player, (int)GUEST_GET_WORD(menu->dialogData));
                return 0;
            }
        }
    }
    release_pending_buffers();
    return 1;
}
