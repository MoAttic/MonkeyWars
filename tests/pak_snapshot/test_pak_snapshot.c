/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Controller Pak snapshot menu on the 64 bit build: the start of the profile load and the rating of a pak as a save
   target. The note layer under them is faked, and every dialog the game opens is recorded with its words. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LONE/g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability.H"
#include "COMMON/LONE/g_pakProfileActionDialogResource.H"
#include "COMMON/MENURECAT24.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void test_guest_arena(void *base, size_t size);
extern void test_guest_region(void *base, size_t size);
extern unsigned int test_guest_word(const void *host);

extern void Snapshot_BeginProfileLoad(Shared_PakMenu *menu);
extern s32 Snapshot_EvaluateSaveChannel(void *unused, s32 ch, s32 *bestCh, s32 *bestScore);

enum { NOTES = 16 };

static struct {
    Shared_PakMenu menu;
    struct PakNotesMenuItem items[21];
    struct PakMenuSlot slot;
    struct ActorOwnerView owner_view;
    GameplayCamera camera;
    char profile_name[16], snapshot_name[16];
} arena;

/* Globals the game reads or writes. The text ones the game passes by word are lent to the guest word map. */
s32 g_pakSaveMenuActiveDe, g_pakNoteSelectProbesNote, g_pakProfileLoadActive, g_pakProfileLoadMode_de;
s32 g_pakNoteTitleSelector, g_pakMenuPromptAccepted, g_pakUseScannedChannel, g_pakPlayerMessagePending;
s32 g_introSelectedItem, g_worldSnapshotNoteBytes;
char g_matchEndingTeamWheelClose[8];
char g_pakStatusPromptAlternate[8];
char g_pakProfileActionDialogResource[8];
char g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability[8];
char g_pakChannelReadyMessage_SnapshotCheckstatusprompt[8];
char g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt[8];
__typeof__(g_pakProfileGameNameFixed) g_pakProfileGameNameFixed;
__typeof__(g_pakSnapshotGameNameFixed) g_pakSnapshotGameNameFixed;

/* The note layer: per channel a status, a ready flag, an id repair flag, free pages and notes, and the note names. */
static s32 probed_channel = -1;
static s32 status_value, ready_value, repair_value;
static s32 free_pages_result, free_pages, count_result, free_notes;
static s32 pages_channel, count_channel;
static const char *note_names[NOTES];
static int mark_calls;
static int name_reads;

void Note_ProbeStatus(s32 ch) { probed_channel = ch; }
s32 Note_GetStatus(s32 ch) { return ch == probed_channel ? status_value : -1; }
s32 Note_IsChannelReady(s32 ch) { return ch == probed_channel ? ready_value : -1; }
s32 Note_NeedsIdRepair(s32 ch) { return ch == probed_channel ? repair_value : -1; }
void Snapshot_MarkSaveNotes(Shared_PakMenu *menu) {
    assert(menu == &arena.menu);
    ++mark_calls;
}

static struct {
    int calls;
    char *buffer, *text;
    int player, slot, extra;
} dialog;

void Menu_OpenDialog(char *buffer, char *text, int player, int slot, int extra) {
    ++dialog.calls;
    dialog.buffer = buffer;
    dialog.text = text;
    dialog.player = player;
    dialog.slot = slot;
    dialog.extra = extra;
}

s32 Note_GetNoteGameName(s32 ch, s32 index, u8 **state) {
    (void)ch;
    name_reads++;
    *state = (u8 *)note_names[index];
    return 0;
}
void Note_DecodeNoteText(u8 *state, u8 *name, s32 size) {
    size_t length = state == 0 ? 0 : strlen((const char *)state);
    memset(name, 0, (size_t)size);
    if (length > (size_t)size - 1) length = (size_t)size - 1;
    if (length > 0) memcpy(name, state, length);
}
s32 Note_GetFreePages(s32 ch, s32 *pages) {
    pages_channel = ch;
    *pages = free_pages;
    return free_pages_result;
}
s32 Note_CountFreeNotes(s32 ch, s32 *notes) {
    count_channel = ch;
    *notes = free_notes;
    return count_result;
}
u32 Note_BytesToPakPages(u32 bytes) { return (bytes + 0xFFu) / 256u; }
s32 XPlus_CompareStrings(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

static void set_up(void) {
    memset(&arena, 0, sizeof arena);
    test_guest_arena(&arena, sizeof arena);
    test_guest_region(g_pakStatusPromptAlternate, sizeof g_pakStatusPromptAlternate);
    test_guest_region(g_pakProfileActionDialogResource, sizeof g_pakProfileActionDialogResource);
    arena.menu.items.gword = test_guest_word(arena.items);
    arena.menu.slot.gword = test_guest_word(&arena.slot);
    arena.menu.player.gword = test_guest_word(&arena.owner_view);
    arena.owner_view.owner.gword = test_guest_word(&arena.camera);
    arena.slot.controllerPort = 2;
    memcpy(arena.profile_name, "PROFILE", 8);
    memcpy(arena.snapshot_name, "SNAPSHOT", 9);
    g_pakProfileGameNameFixed.gword = test_guest_word(arena.profile_name);
    g_pakSnapshotGameNameFixed.gword = test_guest_word(arena.snapshot_name);
    arena.items[20].flags = 0xFFFFFFFFu;
    g_pakSaveMenuActiveDe = g_pakNoteSelectProbesNote = g_pakProfileLoadActive = 7;
    g_pakProfileLoadMode_de = g_pakNoteTitleSelector = g_pakMenuPromptAccepted = g_pakUseScannedChannel = 7;
    g_pakPlayerMessagePending = 0;
    probed_channel = -1;
    status_value = ready_value = repair_value = 0;
    free_pages_result = count_result = 0;
    free_pages = free_notes = 0;
    pages_channel = count_channel = -1;
    for (int note = 0; note < NOTES; ++note) note_names[note] = 0;
    mark_calls = 0;
    name_reads = 0;
    g_introSelectedItem = 3;
    g_worldSnapshotNoteBytes = 0;
    memset(&dialog, 0, sizeof dialog);
}

static void check_mode_flags(void) {
    assert(g_pakSaveMenuActiveDe == 0 && g_pakNoteSelectProbesNote == 0 && g_pakUseScannedChannel == 0);
    assert(g_pakProfileLoadActive == 1 && g_pakProfileLoadMode_de == 1 && g_pakNoteTitleSelector == 1);
    assert(arena.items[20].flags == 0xFEFFFFFFu && arena.items[19].flags == 0 && arena.items[0].flags == 0);
}

static void test_begin_load_with_pending_message(void) {
    set_up();
    g_pakPlayerMessagePending = 1;
    Snapshot_BeginProfileLoad(&arena.menu);
    check_mode_flags();
    assert(g_pakMenuPromptAccepted == 1 && probed_channel == -1 && mark_calls == 0);
    assert(dialog.calls == 1 && dialog.buffer == (char *)&arena.camera.messageList);
    assert(dialog.text == g_pakStatusPromptAlternate && dialog.extra == 0);
    assert((unsigned)dialog.player == arena.menu.player.gword && (unsigned)dialog.slot == arena.menu.slot.gword);
}

static void test_begin_load_without_a_pak_status(void) {
    set_up();
    status_value = 0;
    Snapshot_BeginProfileLoad(&arena.menu);
    check_mode_flags();
    assert(probed_channel == 2 && mark_calls == 1 && dialog.calls == 0 && g_pakMenuPromptAccepted == 0);
}

static void test_begin_load_prompts(void) {
    set_up();
    status_value = 5;
    ready_value = 1;
    Snapshot_BeginProfileLoad(&arena.menu);
    assert(g_pakMenuPromptAccepted == 1 && mark_calls == 0 && dialog.calls == 1);
    assert(dialog.buffer == g_matchEndingTeamWheelClose && dialog.text == g_pakChannelReadyMessage_SnapshotCheckstatusprompt);
    assert(dialog.extra == (int)test_guest_word(g_pakStatusPromptAlternate));
    assert((unsigned)dialog.player == arena.menu.player.gword && (unsigned)dialog.slot == arena.menu.slot.gword);

    set_up();
    status_value = 5;
    ready_value = 0;
    repair_value = 1;
    Snapshot_BeginProfileLoad(&arena.menu);
    assert(dialog.calls == 1 && dialog.text == g_pakDialogIdRepair_SnapshotCheckeuropeansaveavailability);
    assert(dialog.extra == (int)test_guest_word(g_pakProfileActionDialogResource));

    set_up();
    status_value = 5;
    Snapshot_BeginProfileLoad(&arena.menu);
    assert(dialog.calls == 1 && dialog.text == g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt);
    assert(dialog.extra == (int)test_guest_word(g_pakStatusPromptAlternate));
}

static void test_evaluate_finds_a_game_note(void) {
    s32 best_channel = -5, best_score = 7;
    set_up();
    note_names[4] = "PROFILE";
    assert(Snapshot_EvaluateSaveChannel(0, 1, &best_channel, &best_score) == 1);
    assert(best_channel == 1 && best_score == 123 && pages_channel == -1);
    assert(name_reads == 5 + NOTES); /* the first search stops at note 4, the second one still runs in full */
    set_up();
    best_channel = -5;
    best_score = 7;
    note_names[15] = "SNAPSHOT";
    assert(Snapshot_EvaluateSaveChannel(0, 3, &best_channel, &best_score) == 1);
    assert(best_channel == 3 && best_score == 123);
}

static void test_evaluate_rates_free_space(void) {
    s32 best_channel = -5, best_score = 7;
    set_up();
    g_worldSnapshotNoteBytes = 752; /* 752 + 1552 = 2304 bytes in all: 9 pages */
    free_pages = 9;
    free_notes = 1;
    /* Room for the note: the pak is usable and nothing is recorded. */
    assert(Snapshot_EvaluateSaveChannel(0, 2, &best_channel, &best_score) == 1);
    assert(best_channel == -5 && best_score == 7 && pages_channel == 3 && count_channel == 3);
    /* Too few pages: not usable, and its need beats a lower score. */
    free_pages = 8;
    assert(Snapshot_EvaluateSaveChannel(0, 2, &best_channel, &best_score) == 0);
    assert(best_channel == 2 && best_score == 9);
    /* A need that does not beat the best so far leaves it. */
    best_channel = 1;
    best_score = 20;
    assert(Snapshot_EvaluateSaveChannel(0, 2, &best_channel, &best_score) == 0);
    assert(best_channel == 1 && best_score == 20);
    /* No free note at all fails the same way. */
    free_pages = 100;
    free_notes = 0;
    best_score = 1;
    assert(Snapshot_EvaluateSaveChannel(0, 0, &best_channel, &best_score) == 0);
    assert(best_channel == 0 && best_score == 9);
}

static void test_evaluate_read_errors(void) {
    s32 best_channel = -5, best_score = 7;
    set_up();
    free_pages_result = -3;
    assert(Snapshot_EvaluateSaveChannel(0, 2, &best_channel, &best_score) == 0);
    assert(count_channel == -1 && best_channel == -5 && best_score == 7);
    set_up();
    count_result = 4;
    assert(Snapshot_EvaluateSaveChannel(0, 2, &best_channel, &best_score) == 0);
    assert(count_channel == 3 && best_channel == -5 && best_score == 7);
}

int main(void) {
    test_begin_load_with_pending_message();
    test_begin_load_without_a_pak_status();
    test_begin_load_prompts();
    test_evaluate_finds_a_game_note();
    test_evaluate_rates_free_space();
    test_evaluate_read_errors();
    puts("pak_snapshot: ok");
    return 0;
}
