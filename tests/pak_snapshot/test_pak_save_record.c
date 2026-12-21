/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Controller Pak save modules on the 64 bit build: the start of a block load, the save of the controller record and
   the save of the snapshot. The note layer is faked, and every dialog and saved note is recorded. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/LONE/g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability.H"
#include "COMMON/MENURECAT24.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/PAK_SAVE_TEXT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void test_guest_arena(void *base, size_t size);
extern void test_guest_region(void *base, size_t size);
extern unsigned int test_guest_word(const void *host);

extern void Snapshot_BeginBlockLoad(Shared_PakMenu *menu);
extern s32 Snapshot_SaveControllerRecord(s32 unused, struct Shared_PakMenu *menu, s32 unusedEvent);
extern s32 Snapshot_SaveSnapshotAndClose(void *unused, Shared_PakMenu *menu);

enum { RECORD_BYTES = 24 };

static struct {
    Shared_PakMenu menu;
    struct PakNotesMenuItem items[21];
    struct PakMenuSlot slot;
    ActorOwnerView player;
    SaveSnapshot snapshot;
    char profile_name[16], snapshot_name[16], game_code[8];
    char handle_a[8], handle_b[8];
} arena;

s32 g_pakNoteTitleSelector, g_pakSaveMenuActiveDe, g_pakNoteSelectProbesNote, g_pakProfileLoadActive;
s32 g_pakProfileLoadMode_de, g_pakMenuPromptAccepted, g_pakUseScannedChannel, g_pakPlayerMessagePending;
s32 g_introSelectedItem;
u32 g_worldSnapshotNoteBytes;
char g_matchEndingTeamWheelClose[8];
char g_controllerPakNotReadyDialogResource[8], g_controllerPakReadyDialogResource[8];
char g_pakChannelReadyMessage_SnapshotCheckstatusprompt[8], g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt[8];
char g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability[8];
char g_pakPortZeroPrompt_de[8], g_pakPortOnePrompt_de[8], g_pakPortTwoPrompt_de[8], g_pakPortThreePrompt_de[8];
char g_pakNoSpaceDialog[8], g_pakSaveSuccessDialog[8], g_pakSaveErrorDialog[8], g_pakSnapshotCapacityPromptEuX[8];
unsigned char g_pakControllerRecord[RECORD_BYTES];
__typeof__(g_pakProfileGameNameFixed) g_pakProfileGameNameFixed;
__typeof__(g_pakSnapshotGameNameFixed) g_pakSnapshotGameNameFixed;
__typeof__(g_pakLegacySnapshotGameNameFixed) g_pakLegacySnapshotGameNameFixed;
GUEST_PTR_FIELD(void *) g_pakSnapshotResourceHandle;
GUEST_PTR_FIELD(void *) g_pakLoadedNoteResourceHandle;
__typeof__(g_pakSaveSnapshot) g_pakSaveSnapshot;
GUEST_FIELD(void *) g_controllerPakSnapshotPayload;

/* The note layer. */
static s32 probed_channel, status_value, ready_value, repair_value;
static s32 free_pages, free_pages_result, free_notes, count_result, extension_result, save_result;
static int marks, drains, releases, saves;
static struct {
    s32 channel, size;
    void *data;
    char *name, *code;
    unsigned char bytes[RECORD_BYTES];
} saved;
static struct {
    int calls;
    char *text;
    int player, title, last;
} dialog;

void Note_ProbeStatus(s32 ch) { probed_channel = ch; }
s32 Note_GetStatus(s32 ch) { return ch == probed_channel ? status_value : -1; }
s32 Note_IsChannelReady(s32 ch) { return ch == probed_channel ? ready_value : -1; }
s32 Note_NeedsIdRepair(s32 ch) { return ch == probed_channel ? repair_value : -1; }
void Snapshot_MarkSaveNotes(Shared_PakMenu *menu) {
    assert(menu == &arena.menu);
    ++marks;
}
void Menu_OpenDialog(char *buffer, char *text, int player, int title, int last) {
    assert(buffer == g_matchEndingTeamWheelClose);
    ++dialog.calls;
    dialog.text = text;
    dialog.player = player;
    dialog.title = title;
    dialog.last = last;
}
u32 Note_BytesToPakPages(u32 bytes) { return (bytes + 255u) / 256u; }
s32 Note_GetFreePages(s32 ch, s32 *pages) {
    (void)ch;
    *pages = free_pages;
    return free_pages_result;
}
s32 Note_CountFreeNotes(s32 ch, s32 *notes) {
    (void)ch;
    *notes = free_notes;
    return count_result;
}
s32 Note_FindFreeNoteExtension(s32 ch, char *extension) {
    (void)ch;
    extension[0] = 'A';
    extension[1] = 0;
    return extension_result;
}
s32 Note_SaveNote(s32 ch, s32 size, void *data, char *name, char *extension, char *code) {
    (void)extension;
    ++saves;
    saved.channel = ch;
    saved.size = size;
    saved.data = data;
    saved.name = name;
    saved.code = code;
    if (data == g_pakControllerRecord) memcpy(saved.bytes, data, RECORD_BYTES);
    return save_result;
}
void Cache_DrainAndCompactResources(s32 heap) {
    assert(heap == 0);
    ++drains;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    assert(cache == 0 && resource != 0);
    ++releases;
}

static void set_up(void) {
    int index;
    memset(&arena, 0, sizeof arena);
    test_guest_arena(&arena, sizeof arena);
    test_guest_region(g_controllerPakReadyDialogResource, sizeof g_controllerPakReadyDialogResource);
    test_guest_region(g_controllerPakNotReadyDialogResource, sizeof g_controllerPakNotReadyDialogResource);
    test_guest_region(g_pakPortZeroPrompt_de, sizeof g_pakPortZeroPrompt_de);
    test_guest_region(g_pakPortOnePrompt_de, sizeof g_pakPortOnePrompt_de);
    test_guest_region(g_pakPortTwoPrompt_de, sizeof g_pakPortTwoPrompt_de);
    test_guest_region(g_pakPortThreePrompt_de, sizeof g_pakPortThreePrompt_de);
    arena.menu.items.gword = test_guest_word(arena.items);
    arena.menu.slot.gword = test_guest_word(&arena.slot);
    arena.menu.player.gword = test_guest_word(&arena.player);
    arena.menu.dialogData.gword = 0x777;
    arena.player.controller.gword = 0x555;
    arena.slot.controllerPort = 2;
    memcpy(arena.profile_name, "PROFILE", 8);
    memcpy(arena.snapshot_name, "SNAPSHOT", 9);
    memcpy(arena.game_code, "NRWE", 5);
    g_pakProfileGameNameFixed.gword = test_guest_word(arena.profile_name);
    g_pakSnapshotGameNameFixed.gword = test_guest_word(arena.snapshot_name);
    g_pakLegacySnapshotGameNameFixed.gword = test_guest_word(arena.game_code);
    g_pakSaveSnapshot.gword = test_guest_word(&arena.snapshot);
    g_pakSnapshotResourceHandle.gword = test_guest_word(arena.handle_a);
    g_pakLoadedNoteResourceHandle.gword = test_guest_word(arena.handle_b);
    g_controllerPakSnapshotPayload = (GUEST_FIELD(void *))9;
    for (index = 0; index < RECORD_BYTES; ++index) g_pakControllerRecord[index] = (unsigned char)(index * 7 + 1);
    arena.items[20].flags = 0xFFFFFFFFu;
    g_pakNoteTitleSelector = g_pakSaveMenuActiveDe = g_pakNoteSelectProbesNote = g_pakProfileLoadActive = 9;
    g_pakProfileLoadMode_de = g_pakMenuPromptAccepted = g_pakUseScannedChannel = g_pakPlayerMessagePending = 0;
    g_introSelectedItem = 3;
    g_worldSnapshotNoteBytes = 1000;
    probed_channel = -1;
    status_value = ready_value = repair_value = 0;
    free_pages = 100;
    free_notes = 5;
    free_pages_result = count_result = extension_result = save_result = 0;
    marks = drains = releases = saves = 0;
    memset(&saved, 0, sizeof saved);
    memset(&dialog, 0, sizeof dialog);
}

static void check_block_load_state(void) {
    assert(g_pakNoteTitleSelector == 2 && g_pakSaveMenuActiveDe == 0 && g_pakNoteSelectProbesNote == 0);
    assert(g_pakProfileLoadActive == 1 && g_pakProfileLoadMode_de == 0 && g_pakUseScannedChannel == 0);
}

static void test_begin_block_load(void) {
    set_up();
    g_pakPlayerMessagePending = 1;
    Snapshot_BeginBlockLoad(&arena.menu);
    check_block_load_state();
    assert(g_pakMenuPromptAccepted == 1 && probed_channel == -1 && arena.items[20].flags == 0xFFFFFFFFu);
    assert(dialog.calls == 1 && dialog.text == g_controllerPakNotReadyDialogResource && dialog.last == 0);
    assert((unsigned)dialog.player == arena.menu.player.gword && (unsigned)dialog.title == arena.menu.slot.gword);

    set_up();
    Snapshot_BeginBlockLoad(&arena.menu);
    check_block_load_state();
    assert(probed_channel == 2 && marks == 1 && dialog.calls == 0 && g_pakMenuPromptAccepted == 0);
    assert(arena.items[20].flags == 0xFEFFFFFFu);

    set_up();
    status_value = 4;
    ready_value = 1;
    Snapshot_BeginBlockLoad(&arena.menu);
    assert(g_pakMenuPromptAccepted == 1 && dialog.calls == 1 && dialog.last == 1);
    assert(dialog.text == g_pakChannelReadyMessage_SnapshotCheckstatusprompt);

    set_up();
    status_value = 4;
    repair_value = 1;
    Snapshot_BeginBlockLoad(&arena.menu);
    assert(dialog.text == g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability);
    assert(dialog.last == (int)test_guest_word(g_controllerPakReadyDialogResource));

    set_up();
    status_value = 4;
    Snapshot_BeginBlockLoad(&arena.menu);
    assert(dialog.text == g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt);
    assert(dialog.last == (int)test_guest_word(g_controllerPakNotReadyDialogResource));
}

static void check_released(void) {
    assert(drains == 1 && releases == 2);
    assert(g_pakSnapshotResourceHandle.gword == 0 && g_pakLoadedNoteResourceHandle.gword == 0);
    assert(g_pakSaveSnapshot.gword == 0 && g_controllerPakSnapshotPayload == 0);
}

static void check_kept(void) {
    assert(drains == 0 && releases == 0);
    assert(g_pakSnapshotResourceHandle.gword != 0 && g_pakLoadedNoteResourceHandle.gword != 0 && g_pakSaveSnapshot.gword != 0);
}

static void test_save_controller_record(void) {
    unsigned char before[RECORD_BYTES];
    set_up();
    memcpy(before, g_pakControllerRecord, RECORD_BYTES);
    g_pakSaveMenuActiveDe = 0;
    /* Without the save menu nothing is saved, the buffers are released and there is no dialog. */
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 1);
    check_released();
    assert(saves == 0 && dialog.calls == 0);

    set_up();
    g_pakSaveMenuActiveDe = 1;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 1);
    check_released();
    assert(saves == 1 && saved.channel == 2 && saved.size == RECORD_BYTES && saved.data == g_pakControllerRecord);
    assert(saved.name == arena.profile_name && saved.code == arena.game_code);
    assert(memcmp(saved.bytes, before, RECORD_BYTES) != 0); /* saved in the cartridge's order */
    assert(dialog.calls == 1 && dialog.text == g_pakSaveSuccessDialog);
    assert((unsigned)dialog.player == test_guest_word(&arena.player) && dialog.title == 0x555);
    assert(dialog.last == (int)test_guest_word(g_pakPortTwoPrompt_de));

    set_up();
    g_pakSaveMenuActiveDe = 1;
    save_result = -1;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 1);
    assert(dialog.calls == 1 && dialog.text == g_pakSaveErrorDialog && dialog.last == (int)test_guest_word(g_pakPortTwoPrompt_de));

    /* No room: no pages, no free note, or a read error keep the buffers and say so. */
    set_up();
    g_pakSaveMenuActiveDe = 1;
    free_pages = 0;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 0);
    check_kept();
    assert(saves == 0 && dialog.calls == 1 && dialog.text == g_pakNoSpaceDialog && dialog.last == 0x777 && dialog.title == 0x555);
    set_up();
    g_pakSaveMenuActiveDe = 1;
    free_notes = 0;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 0 && saves == 0 && dialog.text == g_pakNoSpaceDialog);
    set_up();
    g_pakSaveMenuActiveDe = 1;
    count_result = 3;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 0 && dialog.text == g_pakNoSpaceDialog);
    /* A page read error is not a no room case: the buffers are released and nothing is said. */
    set_up();
    g_pakSaveMenuActiveDe = 1;
    free_pages_result = -2;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 1 && dialog.calls == 0 && saves == 0);
    check_released();
    /* No free note extension: nothing is saved and nothing is said. */
    set_up();
    g_pakSaveMenuActiveDe = 1;
    extension_result = 5;
    assert(Snapshot_SaveControllerRecord(0, &arena.menu, 0) == 1 && dialog.calls == 0 && saves == 0);
    check_released();
}

static void test_save_snapshot_and_close(void) {
    set_up();
    g_pakSaveMenuActiveDe = 0;
    assert(Snapshot_SaveSnapshotAndClose(0, &arena.menu) == 1);
    check_released();
    assert(saves == 0 && dialog.calls == 0);

    set_up();
    g_pakSaveMenuActiveDe = 1;
    assert(Snapshot_SaveSnapshotAndClose(0, &arena.menu) == 1);
    check_released();
    assert(saves == 1 && saved.channel == 2 && saved.size == (s32)(1000 + sizeof(SaveSnapshot)));
    assert(saved.data == &arena.snapshot && saved.name == arena.snapshot_name && saved.code == arena.game_code);
    assert(dialog.calls == 0);

    set_up();
    g_pakSaveMenuActiveDe = 1;
    free_pages = 1; /* the snapshot needs more than one page */
    assert(Snapshot_SaveSnapshotAndClose(0, &arena.menu) == 0);
    check_kept();
    assert(saves == 0 && dialog.calls == 1 && dialog.text == g_pakSnapshotCapacityPromptEuX);
    assert((unsigned)dialog.player == test_guest_word(&arena.player) && dialog.title == 0x555 && dialog.last == 0x777);

    set_up();
    g_pakSaveMenuActiveDe = 1;
    free_notes = 0;
    assert(Snapshot_SaveSnapshotAndClose(0, &arena.menu) == 0 && dialog.text == g_pakSnapshotCapacityPromptEuX);

    set_up();
    g_pakSaveMenuActiveDe = 1;
    extension_result = 5; /* room, but no extension: nothing is saved and the buffers are released */
    assert(Snapshot_SaveSnapshotAndClose(0, &arena.menu) == 1 && saves == 0 && dialog.calls == 0);
    check_released();
}

int main(void) {
    test_begin_block_load();
    test_save_controller_record();
    test_save_snapshot_and_close();
    puts("pak_save_record: ok");
    return 0;
}
