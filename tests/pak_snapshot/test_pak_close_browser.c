/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Snapshot_CloseNoteBrowser on the 64 bit build: the buffers it releases, and the prompt it opens for each menu mode. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LONE/g_pakDialogPromptScannedChannel.H"
#include "COMMON/MENURECAT24.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void test_guest_arena(void *base, size_t size);
extern void test_guest_region(void *base, size_t size);
extern unsigned int test_guest_word(const void *host);

extern s32 Snapshot_CloseNoteBrowser(void *unused, PakNoteBrowserContext *menu);

static struct {
    PakNoteBrowserContext menu;
    PakNoteBrowserContext other_menu;
    struct PakMenuSlot slot;
    SharedPlayer player;
    SharedPlayer scanned_player;
    GameplayCamera camera;
    char buffers[64];
} arena;

s32 g_pakUseScannedChannel, g_pakCancelStateWord, g_pakRecheckRequested, g_pakRequestLatched, g_pakUsable;
s32 g_pakProbeRequested, g_pakProfileLoadMode_de, g_pakProfileLoadActive, g_pakSaveMenuActiveDe, g_pakMenuPromptAccepted;
s32 g_introSelectedItem;
__typeof__(g_pakSnapshotResourceHandle) g_pakSnapshotResourceHandle;
__typeof__(g_pakLoadedNoteResourceHandle) g_pakLoadedNoteResourceHandle;
__typeof__(g_pakSaveSnapshot) g_pakSaveSnapshot;
GUEST_FIELD(void *) g_controllerPakSnapshotPayload;
char g_matchEndingTeamWheelClose[8];
char g_playerMenuDialogTable[8];
char g_pakPortZeroPrompt_de[8], g_pakPortOnePrompt_de[8], g_pakPortTwoPrompt_de[8], g_pakPortThreePrompt_de[8];
char g_controllerPakNotReadyDialogResource[8];
char g_pakDialogPromptScannedChannel[8];
unsigned char g_playerViewRenderContext[sizeof(Shared_MenuData)];

static int drains, releases;
static void *released[2];
static struct {
    int calls;
    void *buffer;
    char *text;
    int player, title;
    s32 channel;
} dialog;
static void *found_profiles;
static PakMenuSlot *found_slot;

void Cache_ReleaseResource(void *cache, void *resource) {
    assert(cache == 0 && releases < 2);
    released[releases++] = resource;
}
void Cache_DrainAndCompactResources(s32 heap) {
    assert(heap == 0);
    ++drains;
}
void Menu_OpenDialog(void *buffer, char *message, int player, int title, s32 channel) {
    ++dialog.calls;
    dialog.buffer = buffer;
    dialog.text = message;
    dialog.player = player;
    dialog.title = title;
    dialog.channel = channel;
}
SharedPlayer *Playerai_FindPlayerByController(void *profiles, PakMenuSlot *slot) {
    found_profiles = profiles;
    found_slot = slot;
    return &arena.player;
}

static void set_up(void) {
    memset(&arena, 0, sizeof arena);
    memset(g_playerViewRenderContext, 0, sizeof g_playerViewRenderContext);
    test_guest_arena(&arena, sizeof arena);
    arena.menu.slot.gword = test_guest_word(&arena.slot);
    arena.menu.player.gword = test_guest_word(&arena.scanned_player);
    arena.slot.controllerPort = 2;
    arena.player.views5DC.view5DC_6.storage.gword = test_guest_word(&arena.camera);
    arena.player.views5E8.view698_38.title.gword = 0x1234;
    arena.scanned_player.views5DC.view5DC_6.storage.gword = test_guest_word(&arena.camera);
    arena.scanned_player.views5E8.view698_38.title.gword = 0x4321;
    g_pakUseScannedChannel = g_pakProfileLoadMode_de = g_pakProfileLoadActive = g_pakSaveMenuActiveDe = 0;
    g_pakMenuPromptAccepted = 0;
    g_pakCancelStateWord = 9;
    g_pakRecheckRequested = g_pakRequestLatched = g_pakProbeRequested = 5;
    g_pakUsable = 0;
    g_introSelectedItem = 3;
    g_pakSnapshotResourceHandle.gword = 0;
    g_pakLoadedNoteResourceHandle.gword = 0;
    g_pakSaveSnapshot.gword = 7;
    g_controllerPakSnapshotPayload = (GUEST_FIELD(void *))7;
    drains = releases = 0;
    memset(&dialog, 0, sizeof dialog);
    found_profiles = 0;
    found_slot = 0;
}

static void test_releases_the_buffers(void) {
    set_up();
    g_pakSnapshotResourceHandle.gword = test_guest_word(&arena.buffers[8]);
    g_pakLoadedNoteResourceHandle.gword = test_guest_word(&arena.buffers[16]);
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 0);
    assert(drains == 1 && releases == 2 && released[0] == &arena.buffers[8] && released[1] == &arena.buffers[16]);
    assert(g_pakSnapshotResourceHandle.gword == 0 && g_pakLoadedNoteResourceHandle.gword == 0);
    assert(g_pakSaveSnapshot.gword == 0 && g_pakCancelStateWord == 0);

    set_up();
    g_pakLoadedNoteResourceHandle.gword = test_guest_word(&arena.buffers[16]);
    Snapshot_CloseNoteBrowser(0, &arena.menu);
    assert(drains == 1 && releases == 1 && released[0] == &arena.buffers[16]);

    set_up();
    Snapshot_CloseNoteBrowser(0, &arena.menu);
    assert(drains == 0 && releases == 0 && g_pakSaveSnapshot.gword == 0);
}

static void test_scanned_channel(void) {
    set_up();
    g_pakUseScannedChannel = 1;
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 1);
    assert(g_pakRecheckRequested == 0 && g_pakRequestLatched == 0 && g_pakUsable == 1 && g_pakProbeRequested == 0);
    assert(dialog.calls == 1 && dialog.buffer == g_matchEndingTeamWheelClose && dialog.text == g_pakDialogPromptScannedChannel);
    assert(dialog.player == 0 && (unsigned)dialog.title == arena.menu.slot.gword && dialog.channel == 0);
}

static void test_german_menu(void) {
    char *const prompts[4] = {g_pakPortZeroPrompt_de, g_pakPortOnePrompt_de, g_pakPortTwoPrompt_de, g_pakPortThreePrompt_de};
    int port;
    set_up();
    g_pakProfileLoadMode_de = 1;
    g_pakProfileLoadActive = 1;
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 1);
    assert(g_pakMenuPromptAccepted == 1 && found_profiles == g_playerViewRenderContext && found_slot == &arena.slot);
    assert(dialog.calls == 1 && dialog.buffer == &arena.camera.messageList && dialog.text == g_playerMenuDialogTable);
    assert((unsigned)dialog.player == test_guest_word(&arena.player) && dialog.title == 0x1234 && dialog.channel == 2);

    /* Saving prompts by the controller port of the slot, for the player of the menu. */
    for (port = 0; port < 4; ++port) {
        set_up();
        g_pakProfileLoadMode_de = 1;
        g_pakSaveMenuActiveDe = 1;
        arena.slot.controllerPort = (signed char)port;
        assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 1);
        assert(g_pakMenuPromptAccepted == 1 && found_profiles == 0 && dialog.calls == 1);
        assert(dialog.buffer == &arena.camera.messageList && dialog.text == prompts[port] && dialog.channel == port);
        assert((unsigned)dialog.player == test_guest_word(&arena.scanned_player) && dialog.title == 0x4321);
    }
    set_up();
    g_pakProfileLoadMode_de = 1;
    arena.slot.controllerPort = 9; /* a port with no prompt takes the first one */
    g_pakSaveMenuActiveDe = 1;
    Snapshot_CloseNoteBrowser(0, &arena.menu);
    assert(dialog.text == g_pakPortZeroPrompt_de && dialog.channel == 9);

    set_up();
    g_pakProfileLoadMode_de = 1;
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 0 && g_pakMenuPromptAccepted == 0 && dialog.calls == 0);
}

static void test_other_menu(void) {
    set_up();
    g_pakProfileLoadActive = 1;
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 1);
    assert(g_pakMenuPromptAccepted == 1 && found_slot == &arena.slot && dialog.calls == 1);
    assert(dialog.buffer == &((Shared_MenuData *)g_playerViewRenderContext)->dialogOwner);
    assert(dialog.text == g_controllerPakNotReadyDialogResource && (unsigned)dialog.player == test_guest_word(&arena.player));
    assert(dialog.title == 0x1234 && dialog.channel == 2);

    set_up();
    g_pakSaveMenuActiveDe = 1;
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 1 && g_pakMenuPromptAccepted == 1 && dialog.calls == 0);

    set_up();
    assert(Snapshot_CloseNoteBrowser(0, &arena.menu) == 0 && g_pakMenuPromptAccepted == 0 && dialog.calls == 0);
}

int main(void) {
    test_releases_the_buffers();
    test_scanned_channel();
    test_german_menu();
    test_other_menu();
    puts("pak_close_browser: ok");
    return 0;
}
