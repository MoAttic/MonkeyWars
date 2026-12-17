#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
extern void Cache_ReleaseResource(void *, void *);
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/LONE/g_pakDialogPromptScannedChannel.H"
#include "COMMON/LONE/g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/WORLD.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
/* g_worldSnapshotNoteBytes is g_world_AchieveUpdateresultsscreen.noteCount (world + 0x44). The tail reads it as that member, which keeps cse from
 * folding its loads across the snapshot header stores; the two head reads stay plain scalar loads (MIXED). */
extern s32 g_worldSnapshotNoteBytes;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSnapshotResourceHandle;
#else
#line 16
extern void *g_pakSnapshotResourceHandle;
#endif
extern u8 g_pakSingleSaveBlockName[];
#include "COMMON/SHARED_GAMESLOT.H"
extern struct CGameStatus_t g_matchRoundCounters;
#define g_matchRoundCounters STORAGE_VIEW(g_matchRoundCounters, f32 [])
extern u8 g_worldSnapshotNoteData[];
extern void Cache_DrainAndCompactResources(s32);
extern SaveSnapshot **Cache_AllocateResource(s32, s32, s32, void *);
extern void XPlus_FillMemory(void *, s32, s32);

/* eu-x splits this function one word late (its leading lui sits in the
 * preceding data blob), so that version keeps the split asm. */
void Snapshot_CreateSaveSnapshot(u8 *player) {
    s32 snapshotSize = g_worldSnapshotNoteBytes + 1552;
    s32 allocationSize;
    SaveSnapshot **snapshotHandle;
    SaveSnapshot *snapshot;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) {
#else
#line 32
    if (g_pakSnapshotResourceHandle != 0) {
#endif
        Cache_DrainAndCompactResources(0);
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(0, GUEST_GET(g_pakSnapshotResourceHandle, void *));
#else
#line 34
        Cache_ReleaseResource(0, g_pakSnapshotResourceHandle);
#endif
    }
    allocationSize = g_worldSnapshotNoteBytes + 1552;
    snapshotHandle = Cache_AllocateResource(0, allocationSize, 51, g_pakSingleSaveBlockName);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSaveSnapshot, GUEST_GET(*(N64cGuestPtr *)snapshotHandle, void *));
#else
#line 38
    g_pakSaveSnapshot = *snapshotHandle;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSnapshotResourceHandle, snapshotHandle);
#else
#line 39
    g_pakSnapshotResourceHandle = snapshotHandle;
#endif
#if __SIZEOF_POINTER__ > 4
    XPlus_FillMemory(GUEST_GET(g_pakSaveSnapshot, SaveSnapshot *), 0, allocationSize);
#else
#line 40
    XPlus_FillMemory(g_pakSaveSnapshot, 0, allocationSize);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakSaveSnapshot, SaveSnapshot *)->player = *(Copy70 *)(&((Shared_ActorView *)player)->state);
#else
#line 41
    g_pakSaveSnapshot->player = *(Copy70 *)(&((Shared_ActorView *)player)->state);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakSaveSnapshot, SaveSnapshot *)->world = *(Copy584 *)&g_gameSettings;
#else
#line 42
    g_pakSaveSnapshot->world = *(Copy584 *)&g_gameSettings;
#endif
#if __SIZEOF_POINTER__ > 4
    snapshot = GUEST_GET(g_pakSaveSnapshot, SaveSnapshot *);
#else
#line 43
    snapshot = g_pakSaveSnapshot;
#endif
    snapshot->view[0] = g_matchRoundCounters[0];
    snapshot->view[1] = g_matchRoundCounters[1];
    snapshot->view[2] = g_matchRoundCounters[2];
    snapshot->view[3] = g_matchRoundCounters[3];
    snapshot->size = snapshotSize;
    snapshot->dataSize = g_world.noteCount;
    Libc_CopyBytes(snapshot->name, g_worldSnapshotNoteData, g_world.noteCount);
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern char *g_pakLegacySnapshotGameNames[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakCompanyCodes[];
#else
#line 55
extern char *g_pakCompanyCodes[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNames[];
#else
#line 56
extern char *g_pakProfileGameNames[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSnapshotGameNames[];
#else
#line 57
extern char *g_pakSnapshotGameNames[];
#endif
#if __SIZEOF_POINTER__ > 4
#define PAK_CODE GUEST_GET(g_pakLegacySnapshotGameNames[g_languageIndex], char *)
#define PAK_COMPANY GUEST_GET(g_pakCompanyCodes[g_languageIndex], char *)
#define PAK_TITLE1 GUEST_GET(g_pakProfileGameNames[getSettings()->language], char *)
#define PAK_TITLE2 GUEST_GET(g_pakSnapshotGameNames[getSettings()->language], char *)
#else
#line 58
#define PAK_CODE g_pakLegacySnapshotGameNames[g_languageIndex]
#define PAK_COMPANY g_pakCompanyCodes[g_languageIndex]
#define PAK_TITLE1 g_pakProfileGameNames[getSettings()->language]
#define PAK_TITLE2 g_pakSnapshotGameNames[getSettings()->language]
#endif
#else
#if __SIZEOF_POINTER__ > 4
#define PAK_CODE GUEST_GET(g_pakLegacySnapshotGameNameFixed, char *)
#define PAK_COMPANY GUEST_GET(g_pakCompanyCodeFixed, char *)
#define PAK_TITLE1 GUEST_GET(g_pakProfileGameNameFixed, char *)
#define PAK_TITLE2 GUEST_GET(g_pakSnapshotGameNameFixed, char *)
#else
#line 63
#define PAK_CODE g_pakLegacySnapshotGameNameFixed
#define PAK_COMPANY g_pakCompanyCodeFixed
#define PAK_TITLE1 g_pakProfileGameNameFixed
#define PAK_TITLE2 g_pakSnapshotGameNameFixed
#endif
#endif
extern s32 g_introSelectedItem, g_pakNoteTitleSelector;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakProfileGameNameFixed, g_pakSnapshotGameNameFixed, g_pakCompanyCodeFixed;
#else
#line 69
extern char *g_pakProfileGameNameFixed, *g_pakSnapshotGameNameFixed, *g_pakCompanyCodeFixed;
#endif

extern s32 g_pakUseScannedChannel;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakLegacySnapshotGameNameFixed;
#else
#line 73
extern char *g_pakLegacySnapshotGameNameFixed;
#endif

extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, char *name, char *ext, s32 *size,
                         char *company, char *code);
extern s32 XPlus_StringLength(char *);

/* Inlined into each title lookup: the loop pass merges the two address loads into one hoisted register,
 * which then outranks the loop-hoisted length constants 4 and 2 (a local pointer loses that race). */
static __inline__ Shared_Game *getSettings(void) {
    return &g_gameSettings;
}

void Snapshot_MarkSaveNotes(Shared_PakMenu *menu) {
    s32 ch;
    s32 i;
    s32 other;
    s32 result;
    s32 match;
    char *title;
    char ext[8];
    char company[8];
    char code[8];
    char name[16];
    s32 exists;
    s32 size;

    if (g_pakUseScannedChannel != 0) {
        ch = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        ch = GUEST_GET(menu->owner, PakMenuSlot *)->controllerPort;
#else
#line 102
        ch = menu->owner->controllerPort;
#endif
#line 103
    }
    for (i = 0; i < 16; i++) {
        result = Note_ReadNoteInfo(ch, i, &exists, name, ext, &size, company, code);
        other = 1;
        if (result == 0 && exists != 0) {
            switch (g_pakNoteTitleSelector) {
                case 1:
                    if (XPlus_StringLength(code) == 4 && XPlus_StringLength(company) == 2 &&
                        XPlus_CompareStrings(code, PAK_CODE) == 0 && XPlus_CompareStrings(company, PAK_COMPANY) == 0) {
                        match = 1;
                    } else {
                        match = 0;
                    }
                    title = PAK_TITLE1;
                    break;
                case 2:
                    if (XPlus_StringLength(code) == 4 && XPlus_StringLength(company) == 2 &&
                        XPlus_CompareStrings(code, PAK_CODE) == 0 && XPlus_CompareStrings(company, PAK_COMPANY) == 0) {
                        match = 1;
                    } else {
                        match = 0;
                    }
                    title = PAK_TITLE2;
                    break;
                case 0:
                default:
                    other = 0;
                    goto done;
            }
            if (XPlus_CompareStrings(name, title) == 0 && match != 0) {
                other = 0;
            }
        }
    done:
        if (other) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(menu->items, struct PakNotesMenuItem *)[i + 3].flags &= ~0x1000000;
#else
#line 138
            menu->items[i + 3].flags &= ~0x1000000;
#endif
#line 139
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(menu->items, struct PakNotesMenuItem *)[i + 3].flags |= 0x1000000;
#else
#line 140
            menu->items[i + 3].flags |= 0x1000000;
#endif
#line 141
        }
    }
}

extern char g_pakPortZeroPrompt_de[], g_pakPortOnePrompt_de[], g_pakPortTwoPrompt_de[], g_pakPortThreePrompt_de[];
static __inline__ char *pakPrompt(s32 *channel) {
    char *result;
    switch (*channel) {
    case 0:
    default: result = g_pakPortZeroPrompt_de; break;
    case 1: result = g_pakPortOnePrompt_de; break;
    case 2: result = g_pakPortTwoPrompt_de; break;
    case 3: result = g_pakPortThreePrompt_de; break;
    }
    return result;
}
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RECORDRECAT1C.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
extern s32 g_pakSaveMenuActiveDe, g_pakProfileLoadMode_de, g_pakUseScannedChannel, g_pakProfileLoadActive, g_pakMenuPromptAccepted, g_introSelectedItem;
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])
extern char g_controllerPakNotReadyDialogResource[];
extern char g_pakStatusPromptAlternate[];
extern char g_pakChangeBusyDialog[], g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt[], g_pakChannelReadyMessage_SnapshotCheckstatusprompt[], g_pakDialogDamagedPak[], g_pakScannedChannelReadyMessage[];
extern void Note_ProbeStatus(s32);
extern s32 Note_GetStatus(s32), Note_IsChannelReady(s32), Note_NeedsIdRepair(s32), Control_TakePakChange(s32);
extern void Menu_OpenDialog(char *, char *, int, int, int);
s32 Snapshot_CheckStatusPrompt(MenuPakBeginProfileLoad *menu, s32 channel, s32 quiet)
{
    s32 result, busy, slot;
    char *prompt, *sel;
    char *message;
    Note_ProbeStatus(channel);
    result = Note_GetStatus(channel);
    sel = 0;
    if (g_pakSaveMenuActiveDe) {
        if (g_pakProfileLoadMode_de) {
            if (g_pakUseScannedChannel) slot = g_introSelectedItem;
#if __SIZEOF_POINTER__ > 4
            else slot = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 178
            else slot = menu->slot->controllerPort;
#endif
#line 179
            sel = pakPrompt(&slot);
        }
    } else if (g_pakProfileLoadActive) {
        sel = g_controllerPakNotReadyDialogResource;
        if (g_pakProfileLoadMode_de) sel = g_pakStatusPromptAlternate;
    } else if (g_pakUseScannedChannel) sel = g_pakDialogPromptScannedChannel;
    prompt = sel;
    if (!prompt) return 0;
    busy = Control_TakePakChange(channel);
    if ((result == 0 || busy != 0) && result != -2) {
        if (busy) {
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChangeBusyDialog, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_WORD(int, prompt));
#else
#line 190
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChangeBusyDialog, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, prompt));
#endif
#line 191
            return -1;
        }
        return result;
    }
    if (Note_IsChannelReady(channel)) {
        g_pakMenuPromptAccepted = 1;
        if (g_pakUseScannedChannel) message = g_pakScannedChannelReadyMessage;
        else {
            if (g_pakSaveMenuActiveDe) message = g_pakDialogDamagedPak;
            else message = g_pakChannelReadyMessage_SnapshotCheckstatusprompt;
        }
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, message, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_WORD(int, prompt));
#else
#line 202
        Menu_OpenDialog(g_matchEndingTeamWheelClose, message, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, prompt));
#endif
#line 203
    } else if (!quiet) {
        g_pakMenuPromptAccepted = 1;
        if (Note_NeedsIdRepair(channel))
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_WORD(int, prompt));
#else
#line 206
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, prompt));
#endif
#line 207
#if __SIZEOF_POINTER__ > 4
        else Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_WORD(int, prompt));
#else
#line 207
        else Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, prompt));
#endif
#line 208
    } else if (result != -2) result = 0;
    return result;
}

#include "COMMON/SHAREDPLAYER.H"
extern void Cache_ReleaseResource(void *, void *);
extern s32 g_pakSaveMenuActiveDe, g_pakNoteSelectProbesNote, g_pakProfileLoadActive, g_pakProfileLoadMode_de, g_pakNoteTitleSelector, g_pakMenuPromptAccepted, g_pakUseScannedChannel, g_pakPlayerMessagePending, g_introSelectedItem;
extern struct Saved g_pakControllerRecord;
extern struct { u8 value; } g_controllerPakPreviewProfileFlags;
extern u8 g_pakPreviewProfilePaddingByte1, g_pakPreviewProfilePaddingByte2, g_pakPreviewProfilePaddingByte3;
extern u8 g_controllerPakPreviewProfileName[];
extern struct { u16 value; } g_pakProfileSavedWordOne, g_pakProfileSavedWordTwo, g_pakProfileSavedWordThree;
extern char g_pakDialogDamagedPak[];
extern char g_playerMenuDialogRomResource[];
extern char g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt[];
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])
extern void Note_ProbeStatus(s32 ch);
extern s32 Note_GetStatus(s32 ch);
extern s32 Note_IsChannelReady(s32 ch);
extern s32 Note_NeedsIdRepair(s32 ch);
extern u32 Note_Crc32(void *data, u32 size, u32 seed);


/* Enters pak menu mode 1 on the selected channel: shows the pending message (g_pakPlayerMessagePending) with the channel's
   prompt, else probes the Controller Pak; with no pak data it saves the player's profile (flags, four words
   and eight name bytes) with its checksum and opens the note list through Snapshot_MarkSaveNotes, otherwise it
   shows the g_pakDialogDamagedPak, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability or g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt prompt. */
void Snapshot_BeginProfileSave(Shared_PakMenu *menu) {
#if __SIZEOF_POINTER__ > 4
    ActorOwnerView *owner = GUEST_GET(menu->player, ActorOwnerView *);
#else
#line 233
    ActorOwnerView *owner = menu->player;
#endif
#line 234
    ActorOwnerView *player;
    PakStatusProfile *profile;
    s32 channel;
    char *prompt;
    s32 i;

    g_pakSaveMenuActiveDe = 1;
    g_pakNoteSelectProbesNote = 1;
    g_pakProfileLoadActive = 0;
    g_pakProfileLoadMode_de = 1;
    g_pakNoteTitleSelector = 0;
    g_pakMenuPromptAccepted = 0;
    g_pakUseScannedChannel = 0;
#if __SIZEOF_POINTER__ > 4
    channel = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 247
    channel = menu->slot->controllerPort;
#endif
#line 248
    player = owner;
    prompt = pakPrompt(&channel);
    if (g_pakPlayerMessagePending) {
        g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog((char *)&(GUEST_GET(GUEST_GET(menu->player, ActorOwnerView *)->owner, GameplayCamera *))->messageList, prompt, GUEST_WORD(int, player), GUEST_GET_WORD(player->controller), 0);
#else
#line 252
        Menu_OpenDialog((char *)&((GameplayCamera *)menu->player->owner)->messageList, prompt, GUEST_WORD(int, player), GUEST_WORD(int, player->controller), 0);
#endif
#line 253
        return;
    }
    if (g_pakUseScannedChannel) {
        Note_ProbeStatus(g_introSelectedItem);
    } else {
#if __SIZEOF_POINTER__ > 4
        Note_ProbeStatus(GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort);
#else
#line 258
        Note_ProbeStatus(menu->slot->controllerPort);
#endif
#line 259
    }
    if (!Note_GetStatus(channel)) {
#if __SIZEOF_POINTER__ > 4
        profile = GUEST_GET(player->profile, PakStatusProfile *);
#else
#line 261
        profile = player->profile;
#endif
#line 262
        g_controllerPakPreviewProfileFlags.value = profile->flags;
        g_pakControllerRecord.values[0] = profile->words[0];
        g_pakProfileSavedWordOne.value = profile->words[1];
        g_pakProfileSavedWordTwo.value = profile->words[2];
        g_pakProfileSavedWordThree.value = profile->words[3];
        g_pakPreviewProfilePaddingByte1 = 0;
        g_pakPreviewProfilePaddingByte2 = 0;
        g_pakPreviewProfilePaddingByte3 = 0;
        for (i = 0; i < 8; i++) {
            g_controllerPakPreviewProfileName[i] = profile->name[i];
        }
        g_pakControllerRecord.checksum = Note_Crc32(&g_pakControllerRecord, 20, 4);
        Snapshot_MarkSaveNotes(menu);
        return;
    }
    g_pakMenuPromptAccepted = 1;
    if (Note_IsChannelReady(channel)) {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogDamagedPak, GUEST_WORD(int, player), GUEST_GET_WORD(player->controller), GUEST_WORD(int, prompt));
#else
#line 279
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogDamagedPak, GUEST_WORD(int, player), GUEST_WORD(int, player->controller), GUEST_WORD(int, prompt));
#endif
#line 280
    } else if (Note_NeedsIdRepair(channel)) {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, GUEST_WORD(int, player), GUEST_GET_WORD(player->controller), GUEST_WORD(int, g_playerMenuDialogRomResource));
#else
#line 281
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability, GUEST_WORD(int, player), GUEST_WORD(int, player->controller), GUEST_WORD(int, g_playerMenuDialogRomResource));
#endif
#line 282
    } else {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, GUEST_WORD(int, player), GUEST_GET_WORD(player->controller), GUEST_WORD(int, prompt));
#else
#line 283
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt, GUEST_WORD(int, player), GUEST_WORD(int, player->controller), GUEST_WORD(int, prompt));
#endif
#line 284
    }
}
