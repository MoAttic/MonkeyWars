#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/LONE/g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RECORDRECAT1C.H"
#include "COMMON/MENURECAT24.H"
#include "TYPES.H"
#include "n64c_pakfmt.h"

/* Enters pak menu mode 2: sets the mode flags, shows the g_controllerPakNotReadyDialogResource prompt when a message is pending (g_pakPlayerMessagePending), and otherwise clears the owner's 0x01000000 flag, probes the Controller Pak on the selected channel, falls back to Snapshot_MarkSaveNotes when Note_GetStatus reports none, and shows the g_pakChannelReadyMessage_SnapshotCheckstatusprompt, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability or g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt prompt according to Note_IsChannelReady_SnapshotEvaluatesavechannel and Note_NeedsIdRepair. */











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
  Shared_PakMenu *activeMenu;
  int statusValue;
  char *channelUnavailableDialog;
  s32 ch;
  statusValue = 1;
  g_pakNoteTitleSelector = 2;
  g_pakSaveMenuActiveDe = 0;
  g_pakNoteSelectProbesNote = 0;
  g_pakProfileLoadActive = statusValue;
  g_pakProfileLoadMode_de = 0;
  g_pakMenuPromptAccepted = 0;
  g_pakUseScannedChannel = 0;
#if __SIZEOF_POINTER__ > 4
  ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 47
  ch = menu->slot->controllerPort;
#endif
#line 48
  if (g_pakPlayerMessagePending != 0)
  {
    g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
    Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakNotReadyDialogResource, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), 0);
#else
#line 51
    Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakNotReadyDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 52
    return;
  }
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(menu->items, struct PakNotesMenuItem *)[20].flags &= ~0x01000000;
#else
#line 54
  menu->items[20].flags &= ~0x01000000;
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
  Note_ProbeStatus(GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort);
#else
#line 55
  Note_ProbeStatus(menu->slot->controllerPort);
#endif
#line 56
  statusValue = 0;
  if (Note_GetStatus(ch) == statusValue)
  {
    Snapshot_MarkSaveNotes(menu);
    return;
  }
  g_pakMenuPromptAccepted = 1;
  if (Note_IsChannelReady(ch) != statusValue)
  {
    channelUnavailableDialog = g_pakChannelReadyMessage_SnapshotCheckstatusprompt;
#if __SIZEOF_POINTER__ > 4
    Menu_OpenDialog(g_matchEndingTeamWheelClose, channelUnavailableDialog, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_WORD(int, (char *) 1));
#else
#line 66
    Menu_OpenDialog(g_matchEndingTeamWheelClose, channelUnavailableDialog, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, (char *) 1));
#endif
#line 67
  }
  else
  {
    activeMenu = menu;
    if (Note_NeedsIdRepair(ch) != 0)
    {
#if __SIZEOF_POINTER__ > 4
      Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, GUEST_GET_WORD(activeMenu->player), GUEST_GET_WORD(menu->slot), GUEST_WORD(int, g_controllerPakReadyDialogResource));
#else
#line 73
      Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, GUEST_WORD(int, activeMenu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, g_controllerPakReadyDialogResource));
#endif
#line 74
    }
    else
    {
#if __SIZEOF_POINTER__ > 4
      Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, GUEST_GET_WORD(activeMenu->player), GUEST_GET_WORD(activeMenu->slot), GUEST_WORD(int, g_controllerPakNotReadyDialogResource));
#else
#line 77
      Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, GUEST_WORD(int, activeMenu->player), GUEST_WORD(int, activeMenu->slot), GUEST_WORD(int, g_controllerPakNotReadyDialogResource));
#endif
#line 78
    }
  }
}

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAK_SAVE_TEXT.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
extern void Cache_ReleaseResource(void *, void *);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSnapshotResourceHandle;
#else
#line 128
extern void *g_pakSnapshotResourceHandle;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakLoadedNoteResourceHandle;
#else
#line 129
extern struct CacheResourceBlockView *g_pakLoadedNoteResourceHandle;
#endif
extern GUEST_FIELD(void *) g_controllerPakSnapshotPayload;
extern struct Saved g_pakControllerRecord;
#define g_pakControllerRecord STORAGE_VIEW(g_pakControllerRecord, char [])
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])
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
/* Save the small controller-pak record when capacity allows, release the
 * pending resources, and show the channel-specific success/error dialog. */
static inline ActorOwnerView *pakRecordChannel(Shared_PakMenu *menu, s32 *channel) {
    if (g_pakUseScannedChannel != 0) {
        *channel = g_introSelectedItem;
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    *channel = GUEST_GET(menu->owner, PakMenuSlot *)->controllerPort;
#else
#line 108
    *channel = menu->owner->controllerPort;
#endif
#line 109
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(menu->player, ActorOwnerView *);
#else
#line 109
    return menu->player;
#endif
#line 110
}

static inline char *pakRecordChannelLabel(s32 channel) {
    switch (channel) {
    case 0:
    default: return g_pakPortZeroPrompt_de;
    case 1: return g_pakPortOnePrompt_de;
    case 2: return g_pakPortTwoPrompt_de;
    case 3: return g_pakPortThreePrompt_de;
    }
}

s32 Snapshot_SaveControllerRecord(s32 unused, struct Shared_PakMenu *menu, s32 unusedEvent)
{
    ActorOwnerView *player, *selectedPlayer;
    char extension[8];
    s32 channel, freeBytes, slots, required, status = 0;
    s32 insufficient = 1;
    s32 attempted = 0;
    selectedPlayer = pakRecordChannel(menu, &channel);
    player = selectedPlayer;
    if (g_pakSaveMenuActiveDe != 0) {
        required = Note_BytesToPakPages(24);
        status = Note_GetFreePages(channel, &freeBytes);
        if (status == 0) {
            if (required <= freeBytes) {
                status = Note_CountFreeNotes(channel, &slots);
                if (status == 0 && slots != 0) {
                    insufficient = 0;
                    status = Note_FindFreeNoteExtension(channel, extension);
                    if (status == 0) {
                        attempted = 1;
                        /* The note holds the cartridge's bytes: card order settings, then the CRC-32 (n64c_pakfmt.h). */
                        n64c_pakfmt_control_encode((unsigned char *)g_pakControllerRecord);
                        status = Note_SaveNote(channel, 24, g_pakControllerRecord,
                                              RW_PAK_RECORD_TITLE, extension, RW_PAK_GAME_CODE);
                        n64c_pakfmt_control_decode((unsigned char *)g_pakControllerRecord);
                    }
                }
            }
            if (insufficient != 0) {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, rw_pak_no_space_dialog(), GUEST_WORD(int, player),
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET_WORD(player->controller), GUEST_GET_WORD(menu->dialogData));
#else
#line 149
                                GUEST_WORD(int, (PakMenuSlot *)player->controller), GUEST_WORD(int, menu->dialogData));
#endif
#line 150
                return 0;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0 || GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) Cache_DrainAndCompactResources(0);
#else
#line 154
    if (g_pakSnapshotResourceHandle != 0 || g_pakLoadedNoteResourceHandle != 0) Cache_DrainAndCompactResources(0);
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) Cache_ReleaseResource(0, GUEST_GET(g_pakSnapshotResourceHandle, void *));
#else
#line 155
    if (g_pakSnapshotResourceHandle != 0) Cache_ReleaseResource(0, g_pakSnapshotResourceHandle);
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 156
    if (g_pakLoadedNoteResourceHandle != 0) Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSnapshotResourceHandle, 0);
#else
#line 157
    g_pakSnapshotResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakLoadedNoteResourceHandle, 0);
#else
#line 158
    g_pakLoadedNoteResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSaveSnapshot, 0);
#else
#line 159
    g_pakSaveSnapshot = 0;
#endif
    g_controllerPakSnapshotPayload = 0;
    if (!attempted) return 1;
    if (status == 0) {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, rw_pak_save_success_dialog(), GUEST_WORD(int, player),
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET_WORD(player->controller), GUEST_WORD(int, pakRecordChannelLabel(channel)));
#else
#line 164
                        GUEST_WORD(int, (PakMenuSlot *)player->controller), GUEST_WORD(int, pakRecordChannelLabel(channel)));
#endif
#line 165
    } else {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, rw_pak_save_error_dialog(), GUEST_WORD(int, player),
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET_WORD(player->controller), GUEST_WORD(int, pakRecordChannelLabel(channel)));
#else
#line 167
                        GUEST_WORD(int, (PakMenuSlot *)player->controller), GUEST_WORD(int, pakRecordChannelLabel(channel)));
#endif
#line 168
    }
    return 1;
}

extern u32 g_worldSnapshotNoteBytes;
extern char g_pakSnapshotCapacityPromptEuX[];
/* The capacity prompt is per release. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern char g_pakSnapshotCapacityPromptEu[];
static inline char *pakSnapshotCapacityPrompt(void) { return g_pakSnapshotCapacityPromptEu; }
#else
#if defined(VERSION_US_REV1)
static inline char *pakSnapshotCapacityPrompt(void) { return g_pakSnapshotCapacityPromptEuX; }
#elif defined(VERSION_US)
extern char g_pakSnapshotCapacityPromptUsRev1[];
static inline char *pakSnapshotCapacityPrompt(void) { return g_pakSnapshotCapacityPromptUsRev1; }
#else
extern char g_pakSnapshotCapacityPromptDe[];
static inline char *pakSnapshotCapacityPrompt(void) { return g_pakSnapshotCapacityPromptDe; }
#endif
#endif
/* Save the snapshot only when both page and note capacity are available;
 * retain pending resources while showing the insufficient-capacity prompt. */
s32 Snapshot_SaveSnapshotAndClose(void *unused, Shared_PakMenu *menu) {
    ActorOwnerView *player, *selectedPlayer;
    char extension[8];
    s32 channel, freePages, freeNotes;
    s32 snapshotBytes, required, status;
    s32 showPrompt = 1;
    selectedPlayer = pakRecordChannel(menu, &channel);
    player = selectedPlayer;
    snapshotBytes = g_worldSnapshotNoteBytes + sizeof(SaveSnapshot);
    if (g_pakSaveMenuActiveDe != 0) {
        required = Note_BytesToPakPages(snapshotBytes);
        status = Note_GetFreePages(channel, &freePages);
        if (status == 0) {
            if (required <= freePages) {
                if (Note_CountFreeNotes(channel, &freeNotes) == 0 && freeNotes != 0) {
                    showPrompt = 0;
                    if (Note_FindFreeNoteExtension(channel, extension) == 0) {
#if __SIZEOF_POINTER__ > 4
                        Note_SaveNote(channel, snapshotBytes, GUEST_GET(g_pakSaveSnapshot, SaveSnapshot *),
                                     RW_PAK_SNAPSHOT_TITLE, extension, RW_PAK_GAME_CODE);
#else
#line 208
                        Note_SaveNote(channel, snapshotBytes, g_pakSaveSnapshot,
                                     RW_PAK_SNAPSHOT_TITLE, extension, RW_PAK_GAME_CODE);
#endif
                    }
                }
            }
            if (showPrompt != 0) {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, pakSnapshotCapacityPrompt(), GUEST_WORD(int, player),
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET_WORD(player->controller), GUEST_GET_WORD(menu->dialogData));
#else
#line 215
                                GUEST_WORD(int, (PakMenuSlot *)player->controller), GUEST_WORD(int, menu->dialogData));
#endif
#line 216
                return 0;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0 || GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) Cache_DrainAndCompactResources(0);
#else
#line 220
    if (g_pakSnapshotResourceHandle != 0 || g_pakLoadedNoteResourceHandle != 0) Cache_DrainAndCompactResources(0);
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) Cache_ReleaseResource(0, GUEST_GET(g_pakSnapshotResourceHandle, void *));
#else
#line 221
    if (g_pakSnapshotResourceHandle != 0) Cache_ReleaseResource(0, g_pakSnapshotResourceHandle);
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 222
    if (g_pakLoadedNoteResourceHandle != 0) Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSnapshotResourceHandle, 0);
#else
#line 223
    g_pakSnapshotResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakLoadedNoteResourceHandle, 0);
#else
#line 224
    g_pakLoadedNoteResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSaveSnapshot, 0);
#else
#line 225
    g_pakSaveSnapshot = 0;
#endif
    g_controllerPakSnapshotPayload = 0;
    return 1;
}
